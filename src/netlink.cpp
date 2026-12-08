#include "netlink.h"

#include <HTTPClient.h>
#include <Preferences.h>
#include <Update.h>
#include <WiFi.h>
#include <ctype.h>
#include <esp_mac.h>
#include <esp_sntp.h>
#include <esp_timer.h>
#include <limits.h>
#include <sys/time.h>
#include <time.h>
#include <stdlib.h>

#include "config.h"
#include "beep.h"
#include "button.h"
#include "connection_timestamp.h"
#include "device_log.h"
#include "measurements.h"

namespace netlink {
namespace {

struct Event {
  uint32_t id;
  int64_t pressUs;
  bool abortRun;
  int64_t epochMs;  // Zeit des Drucks, beim Druck festgehalten (0 = Uhr war noch nicht synchron)
  bool rejected;
  bool demoMode;
  char modeSessionId[40];
};

enum class DeliveryResult { SENT, RETRY, REJECTED };

Event queue[cfg::Net::QUEUE_MAX];
size_t qHead = 0;
size_t qCount = 0;
bool queueOverflow = false;
bool rejectedTrigger = false;
bool rejectionSeen = false;
int64_t lastDeliveredPressUs = 0;
int64_t lastDeliveredAtUs = 0;
int64_t lastRejectedPressUs = 0;
int64_t lastLaneResultPressUs = 0;
LanePressResult lastLaneResult = LanePressResult::UNKNOWN;
uint32_t counter = 0;
uint32_t bootId = 0;
int64_t abortPressUs = 0;
AbortStatus abortResult = AbortStatus::NONE;
portMUX_TYPE qMux = portMUX_INITIALIZER_UNLOCKED;
String deviceMac;
String deviceName;
volatile char tasterLetter = '?';
volatile bool shutdownRequestedFlag = false;
// Akkuwarnung, vom Pi einstellbar (Startwerte aus config.h)
volatile uint8_t lowBatteryPct = cfg::Timing::LOW_BATTERY_PERCENT;
uint16_t batteryZeroMv = 3300;
uint16_t batteryFullMv = 4000;
uint16_t batteryShutdownMv = 3300;
portMUX_TYPE batteryLimitsMux = portMUX_INITIALIZER_UNLOCKED;
RoleInfo roleState;
bool roleValid = false;
int64_t lastValidDisplayPollStartedUs = 0;
bool roleLossPending = false;
uint32_t roleNoneSinceMs = 0;
portMUX_TYPE roleMux = portMUX_INITIALIZER_UNLOCKED;
portMUX_TYPE infoAckMux = portMUX_INITIALIZER_UNLOCKED;
bool infoAckRequested = false;
InfoAckResult infoAckResultState;
// Pi-Adresse einmal aufloesen und merken: ein Namensabruf pro Anfrage kostete teils Sekunden.
volatile uint32_t piIp = 0;
volatile bool pollNow = false;
volatile uint32_t lastServerOkMs = 0;
volatile uint32_t lastPiContactMs = 0;
char displaySeq[48] = "";
bool displayPollFailed = false;
uint32_t displayPollFailureCount = 0;
uint32_t lastDisplayFailureLogMs = 0;
bool displayFailureActive = false;
volatile bool reregisterNow = false;
volatile uint32_t lastSntpSyncMs = 0;
volatile bool hasSntpSync = false;
char persistedModeSessionId[40] = "";
char persistedNoticeId[40] = "";
bool persistedDemoMode = false;
char activeNoticeId[40] = "";
uint32_t activeNoticeUntilMs = 0;
portMUX_TYPE modeMux = portMUX_INITIALIZER_UNLOCKED;

struct ManualAssignmentRequest {
  bool pending = false;
  bool demoMode = false;
  char lane[12] = "";
  char modeSessionId[40] = "";
};
ManualAssignmentRequest manualAssignmentRequest;
ManualAssignmentStatus manualAssignmentStatusState = ManualAssignmentStatus::IDLE;
portMUX_TYPE manualAssignmentMux = portMUX_INITIALIZER_UNLOCKED;

struct ModeAckRequest {
  bool pending = false;
  char modeSessionId[40] = "";
  char releaseNoticeId[40] = "";
};
ModeAckRequest modeAckRequest;
portMUX_TYPE modeAckMux = portMUX_INITIALIZER_UNLOCKED;

volatile bool connectedProfileBad = false;
bool manualWifiOverride = false;
bool manualWifiTargetBad = false;
portMUX_TYPE wifiProfileMux = portMUX_INITIALIZER_UNLOCKED;

// Firmware-Update vom Pi (OTA)
struct OtaOffer {
  bool valid = false;
  char version[16] = "";
  char md5[40] = "";
  uint32_t size = 0;
} otaOffer;
portMUX_TYPE otaMux = portMUX_INITIALIZER_UNLOCKED;
volatile bool otaBusy = false;
volatile uint8_t otaPercent = 0;
char otaFailedVersion[16] = "";  // fehlgeschlagene Version nicht endlos wiederholen

// Zugangsdaten zur Laufzeit: ein per Update installierter Build hat keine eigenen Zugangsdaten.
// Builds mit secrets.h speichern sie im Flash (NVS), alle anderen lesen sie von dort.
struct Creds {
  char ssid[33];
  char pass[65];
  char ssid2[33];
  char pass2[65];
  char host[40];
  char key[48];
  char ntp[40];
} creds;

// Neue WLAN-Daten vom Pi: erst vormerken und bestaetigen. Erst wenn die Verbindung mit den
// bisherigen Daten nicht mehr klappt (der Pi hat sein WLAN umgestellt), werden sie probiert
// und bei Erfolg uebernommen.
struct Pending {
  bool valid = false;
  char ssid[33] = "";
  char pass[65] = "";
  char ssid2[33] = "";
  char pass2[65] = "";
} pend;
portMUX_TYPE pendMux = portMUX_INITIALIZER_UNLOCKED;
volatile uint32_t ackVer = 0;  // zuletzt empfangene WLAN-Fassung, wird als "wv" gemeldet

void jsonStr(const String& s, const char* key, char* out, size_t size);

void onSntpTimeSync(struct timeval*) {
  lastSntpSyncMs = millis();
  hasSntpSync = true;
}

uint32_t fnv(uint32_t h, const char* s) {
  for (; *s; ++s) h = (h ^ (uint8_t)*s) * 16777619u;
  return (h ^ 0xFF) * 16777619u;
}

void loadCreds() {
  Preferences p;
  p.begin("cred", false);
  // Ein Build mit secrets.h ueberschreibt die gespeicherten Daten nur, wenn sich secrets.h
  // geaendert hat; sonst blieben vom Pi gesetzte WLAN-Daten nicht erhalten.
  bool fresh = false;
#if HAVE_SECRETS
  uint32_t sig = 2166136261u;
  const char* srcs[] = {cfg::Net::WIFI_SSID, cfg::Net::WIFI_PASS,  cfg::Net::WIFI2_SSID, cfg::Net::WIFI2_PASS,
                        cfg::Net::PI_HOST,   cfg::Net::API_KEY,    cfg::Net::NTP_SERVER};
  for (const char* s : srcs) sig = fnv(sig, s);
  fresh = p.getUInt("sig", 0) != sig;
#endif
  struct Item {
    const char* name;
    char* out;
    size_t size;
    const char* compiled;
  } items[] = {
      {"ssid", creds.ssid, sizeof(creds.ssid), cfg::Net::WIFI_SSID},
      {"pass", creds.pass, sizeof(creds.pass), cfg::Net::WIFI_PASS},
      {"ssid2", creds.ssid2, sizeof(creds.ssid2), cfg::Net::WIFI2_SSID},
      {"pass2", creds.pass2, sizeof(creds.pass2), cfg::Net::WIFI2_PASS},
      {"host", creds.host, sizeof(creds.host), cfg::Net::PI_HOST},
      {"key", creds.key, sizeof(creds.key), cfg::Net::API_KEY},
      {"ntp", creds.ntp, sizeof(creds.ntp), cfg::Net::NTP_SERVER},
  };
  for (auto& it : items) {
    if (fresh) {
      p.putString(it.name, it.compiled);
      strlcpy(it.out, it.compiled, it.size);
    } else if (p.isKey(it.name)) {
      p.getString(it.name, it.out, it.size);
    } else {
      strlcpy(it.out, it.compiled, it.size);
    }
  }
#if HAVE_SECRETS
  if (fresh) {
    p.putUInt("sig", sig);
    p.putBool("pend", false);
    p.putUInt("ackver", 0);
  }
#endif
  ackVer = p.getUInt("ackver", 0);
  p.getString("modeSess", persistedModeSessionId, sizeof(persistedModeSessionId));
  persistedDemoMode = p.getBool("modeDemo", false);
  p.getString("modeNotice", persistedNoticeId, sizeof(persistedNoticeId));
  if (p.getBool("pend", false)) {
    pend.valid = true;
    p.getString("nssid", pend.ssid, sizeof(pend.ssid));
    p.getString("npass", pend.pass, sizeof(pend.pass));
    p.getString("nssid2", pend.ssid2, sizeof(pend.ssid2));
    p.getString("npass2", pend.pass2, sizeof(pend.pass2));
  }
  p.end();
}

// Neue WLAN-Daten aus der Anzeigeantwort des Pi vormerken und die Fassung bestaetigen.
void storeWifiOffer(const String& body, uint32_t ver) {
  Pending n;
  jsonStr(body, "wifi_ssid1", n.ssid, sizeof(n.ssid));
  jsonStr(body, "wifi_pass1", n.pass, sizeof(n.pass));
  jsonStr(body, "wifi_ssid2", n.ssid2, sizeof(n.ssid2));
  jsonStr(body, "wifi_pass2", n.pass2, sizeof(n.pass2));
  if (!n.ssid[0] || !n.ssid2[0]) return;
  n.valid = strcmp(n.ssid, creds.ssid) || strcmp(n.pass, creds.pass) ||
            strcmp(n.ssid2, creds.ssid2) || strcmp(n.pass2, creds.pass2);
  Preferences p;
  p.begin("cred", false);
  p.putBool("pend", n.valid);
  if (n.valid) {
    p.putString("nssid", n.ssid);
    p.putString("npass", n.pass);
    p.putString("nssid2", n.ssid2);
    p.putString("npass2", n.pass2);
  }
  p.putUInt("ackver", ver);
  p.end();
  portENTER_CRITICAL(&pendMux);
  pend = n;
  portEXIT_CRITICAL(&pendMux);
  ackVer = ver;
}

// Die vorgemerkten Daten haben funktioniert: dauerhaft uebernehmen.
void promotePending() {
  Pending n;
  portENTER_CRITICAL(&pendMux);
  n = pend;
  pend.valid = false;
  portEXIT_CRITICAL(&pendMux);
  if (!n.valid) return;
  strlcpy(creds.ssid, n.ssid, sizeof(creds.ssid));
  strlcpy(creds.pass, n.pass, sizeof(creds.pass));
  strlcpy(creds.ssid2, n.ssid2, sizeof(creds.ssid2));
  strlcpy(creds.pass2, n.pass2, sizeof(creds.pass2));
  Preferences p;
  p.begin("cred", false);
  p.putString("ssid", creds.ssid);
  p.putString("pass", creds.pass);
  p.putString("ssid2", creds.ssid2);
  p.putString("pass2", creds.pass2);
  p.putBool("pend", false);
  p.end();
}

String baseUrl() {
  uint32_t ip = piIp;
  if (ip == 0) {
    IPAddress a;
    if (WiFi.status() == WL_CONNECTED && WiFi.hostByName(creds.host, a) == 1 && (uint32_t)a != 0) {
      piIp = ip = (uint32_t)a;
    }
  }
  String host = ip ? IPAddress(ip).toString() : String(creds.host);
  return String("http://") + host + ":" + String(cfg::Net::PI_PORT);
}

// Bei Verbindungsfehler die Adresse beim naechsten Mal neu aufloesen.
void forgetIp(int code) {
  if (code <= 0) piIp = 0;
  else lastPiContactMs = contactTimestamp(millis());
}

bool peek(Event& e) {
  bool ok = false;
  portENTER_CRITICAL(&qMux);
  for (size_t i = 0; i < qCount; i++) {
    const Event& candidate = queue[(qHead + i) % cfg::Net::QUEUE_MAX];
    if (!candidate.rejected) {
      e = candidate;
      ok = true;
      break;
    }
  }
  portEXIT_CRITICAL(&qMux);
  return ok;
}

bool markRejected(uint32_t id) {
  bool newlyRejected = false;
  portENTER_CRITICAL(&qMux);
  for (size_t i = 0; i < qCount; i++) {
    Event& candidate = queue[(qHead + i) % cfg::Net::QUEUE_MAX];
    if (candidate.id == id) {
      if (!candidate.rejected) {
        newlyRejected = true;
        candidate.rejected = true;
        rejectedTrigger = true;
        rejectionSeen = true;
      }
      break;
    }
  }
  portEXIT_CRITICAL(&qMux);
  return newlyRejected;
}

void removeById(uint32_t id) {
  portENTER_CRITICAL(&qMux);
  for (size_t i = 0; i < qCount; i++) {
    if (queue[(qHead + i) % cfg::Net::QUEUE_MAX].id == id) {
      for (size_t j = i; j + 1 < qCount; j++) {
        queue[(qHead + j) % cfg::Net::QUEUE_MAX] =
            queue[(qHead + j + 1) % cfg::Net::QUEUE_MAX];
      }
      qCount--;
      rejectedTrigger = false;
      for (size_t j = 0; j < qCount; j++) {
        if (queue[(qHead + j) % cfg::Net::QUEUE_MAX].rejected) {
          rejectedTrigger = true;
          break;
        }
      }
      break;
    }
  }
  portEXIT_CRITICAL(&qMux);
}

void logLine(uint32_t id, int attempt, int status, const char* action) {
  device_log::addf("trigger id=%lu attempt=%d http=%d action=%s",
                   static_cast<unsigned long>(id), attempt, status, action);
#if DBG
  Serial.printf("[NET] event=%lu attempt=%d http=%d action=%s\n", (unsigned long)id, attempt, status, action);
#endif
}

// Epoch-Zeit in ms zum Zeitpunkt des Tastendrucks (in Mikrosekunden gerechnet, dann gerundet);
// 0, wenn Uhr noch nicht synchron.
int64_t epochMsFor(int64_t pressUs) {
  int64_t espNow = esp_timer_get_time();
  struct timeval tv;
  gettimeofday(&tv, nullptr);
  if (tv.tv_sec < 1700000000) return 0;
  int64_t nowUs = (int64_t)tv.tv_sec * 1000000 + tv.tv_usec;
  return (nowUs - (espNow - pressUs) + 500) / 1000;
}

// Rueckgabe: HTTP-Status oder <=0 bei Netzwerkfehler/Timeout.
const char* jsonValue(const String& s, const char* key);
bool jsonSimpleString(const String& s, const char* key, char* out, size_t size);

int postTrigger(const Event& e, int64_t ts, LanePressResult& result) {
  String url = baseUrl() + "/api/triggers";
  String triggerId = String(bootId, HEX) + ":" + String((unsigned long long)e.pressUs);
  const char* mode = e.demoMode ? "demo" : "official";
  String body = String("{\"mac\":\"") + deviceMac + "\",\"ts\":" + String((unsigned long long)ts) +
                ",\"trigger_id\":\"" + triggerId + "\",\"stopwatch_ms\":null,\"run_id\":null,"
                "\"mode\":\"" + mode + "\",\"mode_session_id\":\"" + e.modeSessionId + "\"}";
  HTTPClient http;
  http.setConnectTimeout(cfg::Net::HTTP_TIMEOUT_MS);
  http.setTimeout(cfg::Net::HTTP_TIMEOUT_MS);
  http.setFollowRedirects(HTTPC_DISABLE_FOLLOW_REDIRECTS);
  if (!http.begin(url)) return -1;
  http.addHeader("Accept", "application/json");
  http.addHeader("Content-Type", "application/json");
  if (creds.key[0]) http.addHeader("X-Api-Key", creds.key);
  int code = http.POST(body);
  if (code == 200) {
    const String response = http.getString();
    char reason[48];
    if (jsonSimpleString(response, "reason", reason, sizeof(reason))) {
      result = PressFeedback::laneReceipt(reason, false);
    } else if (!jsonValue(response, "reason")) {
      result = PressFeedback::laneReceipt(nullptr, jsonValue(response, "press") != nullptr);
    }
  }
  http.end();
  forgetIp(code);
  return code;
}

int postAbortRun(const Event& e) {
  String url = baseUrl() + "/api/abort-press";
  String triggerId = String(bootId, HEX) + ":" + String((unsigned long long)e.pressUs);
  const char* mode = e.demoMode ? "demo" : "official";
  String body = String("{\"mac\":\"") + deviceMac + "\",\"trigger_id\":\"" + triggerId +
                "\",\"mode\":\"" + mode + "\",\"mode_session_id\":\"" +
                e.modeSessionId + "\"}";
  HTTPClient http;
  http.setConnectTimeout(cfg::Net::HTTP_TIMEOUT_MS);
  http.setTimeout(cfg::Net::HTTP_TIMEOUT_MS);
  http.setFollowRedirects(HTTPC_DISABLE_FOLLOW_REDIRECTS);
  if (!http.begin(url)) return -1;
  http.addHeader("Accept", "application/json");
  http.addHeader("Content-Type", "application/json");
  if (creds.key[0]) http.addHeader("X-Api-Key", creds.key);
  int code = http.POST(body);
  http.end();
  forgetIp(code);
  return code;
}

int postManualAssignment(const ManualAssignmentRequest& assignment) {
  String url = baseUrl() + "/api/taster/preselect";
  const char* mode = assignment.demoMode ? "demo" : "official";
  String body = String("{\"mac\":\"") + deviceMac + "\",\"lane\":\"" + assignment.lane +
                "\",\"mode\":\"" + mode + "\",\"mode_session_id\":\"" +
                assignment.modeSessionId + "\"}";
  HTTPClient http;
  http.setConnectTimeout(cfg::Net::HTTP_TIMEOUT_MS);
  http.setTimeout(cfg::Net::HTTP_TIMEOUT_MS);
  http.setFollowRedirects(HTTPC_DISABLE_FOLLOW_REDIRECTS);
  if (!http.begin(url)) return -1;
  http.addHeader("Accept", "application/json");
  http.addHeader("Content-Type", "application/json");
  if (creds.key[0]) http.addHeader("X-Api-Key", creds.key);
  int code = http.POST(body);
  http.end();
  forgetIp(code);
  return code;
}

int postModeAck(const ModeAckRequest& ack) {
  String url = baseUrl() + "/api/mode/ack";
  String body = String("{\"mac\":\"") + deviceMac +
                "\",\"mode_session_id\":\"" + ack.modeSessionId +
                "\",\"release_notice_id\":\"" + ack.releaseNoticeId + "\"}";
  HTTPClient http;
  http.setConnectTimeout(cfg::Net::HTTP_TIMEOUT_MS);
  http.setTimeout(cfg::Net::HTTP_TIMEOUT_MS);
  http.setFollowRedirects(HTTPC_DISABLE_FOLLOW_REDIRECTS);
  if (!http.begin(url)) return -1;
  http.addHeader("Accept", "application/json");
  http.addHeader("Content-Type", "application/json");
  if (creds.key[0]) http.addHeader("X-Api-Key", creds.key);
  int code = http.POST(body);
  http.end();
  forgetIp(code);
  return code;
}

const char* jsonValue(const String& s, const char* key);

// Vitaldaten (Messwerte) senden. Fehlschlaege werden verworfen, der naechste Wert kommt bald.
void postVitals() {
  if (WiFi.status() != WL_CONNECTED) return;
  const measure::Data m = measure::data();
  static char body[6144];
  char t[16], h[16];
  if (m.ahtOk && isfinite(m.temperature) && isfinite(m.humidity)) {
    snprintf(t, sizeof(t), "%.1f", m.temperature);
    snprintf(h, sizeof(h), "%.1f", m.humidity);
  } else {
    strcpy(t, "null");
    strcpy(h, "null");
  }
  // Feldnamen wie im Stoppuhr-Backend (battery = Prozent, temp, humidity);
  // ts fehlt absichtlich, der Server setzt dann die Empfangszeit.
  // clock_ms stammt aus der SNTP-Uhr. Der Einweg-Versatz zum Pi ist nur eine Diagnosemessung.
  char clock[40] = "";
  int64_t nowEpoch = epochMsFor(esp_timer_get_time());
  if (nowEpoch != 0) snprintf(clock, sizeof(clock), ",\"clock_ms\":%llu", (unsigned long long)nowEpoch);
  const uint32_t syncAgeMs = millis() - lastSntpSyncMs;
  const bool clockSynced = hasSntpSync && syncAgeMs <= cfg::Net::NTP_SYNC_MAX_AGE_MS;
  const long reportedSyncAgeMs = hasSntpSync ? static_cast<long>(syncAgeMs) : -1;
  portENTER_CRITICAL(&qMux);
  const bool rejected = rejectedTrigger;
  const bool wasRejected = rejectionSeen;
  portEXIT_CRITICAL(&qMux);
  const int baseLength = snprintf(body, sizeof(body),
           "{\"mac\":\"%s\",\"battery\":%u,\"battery_raw\":%u,\"temp\":%s,\"humidity\":%s,"
           "\"vbat\":%.3f,\"rssi\":%d,\"ssid\":\"%.32s\",\"fw\":\"%s\",\"uptime_s\":%lu,\"wv\":%lu%s,"
           "\"clock_synced\":%s,\"clock_sync_age_ms\":%ld,"
           "\"trigger_rejected\":%s,\"trigger_rejection_seen\":%s,\"logs\":",
           deviceMac.c_str(), (unsigned)m.vbatPercent, (unsigned)m.vbatPercentRaw, t, h, m.vbatCalc,
           WiFi.RSSI(), WiFi.SSID().c_str(), FW_VERSION, (unsigned long)(millis() / 1000),
           (unsigned long)ackVer, clock, clockSynced ? "true" : "false", reportedSyncAgeMs,
           rejected ? "true" : "false", wasRejected ? "true" : "false");
  if (baseLength < 0 || static_cast<size_t>(baseLength) >= sizeof(body)) {
    device_log::addf("vitals payload prefix too large");
    return;
  }
  const size_t logsLength = device_log::appendJson(body + baseLength, sizeof(body) - baseLength);
  if (!logsLength || static_cast<size_t>(baseLength) + logsLength + 1 >= sizeof(body)) {
    device_log::addf("diagnostic log payload too large");
    return;
  }
  body[baseLength + logsLength] = '}';
  body[baseLength + logsLength + 1] = '\0';

  HTTPClient http;
  http.setConnectTimeout(cfg::Net::HTTP_TIMEOUT_MS);
  http.setTimeout(cfg::Net::HTTP_TIMEOUT_MS);
  if (!http.begin(baseUrl() + "/api/vitals")) return;
  http.addHeader("Content-Type", "application/json");
  if (creds.key[0]) http.addHeader("X-Api-Key", creds.key);
  int code = http.POST(body);
  forgetIp(code);
  if (code == 200) {
    const String response = http.getString();
    const char* sounds = jsonValue(response, "taster_sounds");
    if (sounds && (sounds[0] == '0' || sounds[0] == '1') &&
        (sounds[1] == ',' || sounds[1] == '}' || sounds[1] == ' ')) {
      beep::setNormalSounds(sounds[0] == '1');
    } else if (sounds) {
      device_log::addf("invalid taster sound setting in vitals response");
    }
  }
  http.end();
  if (code != 200) device_log::addf("vitals upload failed http=%d", code);
#if DBG
  Serial.printf("[NET] vitals http=%d\n", code);
#endif
}

// Meldet den Taster beim Server an (POST /api/taster). true: angemeldet.
bool registerTaster() {
  if (WiFi.status() != WL_CONNECTED) return false;
  char body[160];
  snprintf(body, sizeof(body),
           "{\"mac\":\"%s\",\"name\":\"%s\",\"fw\":\"%s\",\"mode_protocol\":%u}",
           deviceMac.c_str(), deviceName.c_str(), FW_VERSION,
           cfg::Net::MODE_PROTOCOL_VERSION);
  HTTPClient http;
  http.setConnectTimeout(cfg::Net::HTTP_TIMEOUT_MS);
  http.setTimeout(cfg::Net::HTTP_TIMEOUT_MS);
  if (!http.begin(baseUrl() + "/api/taster")) return false;
  http.addHeader("Content-Type", "application/json");
  if (creds.key[0]) http.addHeader("X-Api-Key", creds.key);
  int code = http.POST(body);
  forgetIp(code);
  // Antwort: {"ok":true,"taster":{...,"letter":"A",...}}; der Server vergibt den Buchstaben
  if (code == 200) {
    String resp = http.getString();
    int p = resp.indexOf("\"letter\":\"");
    if (p >= 0 && p + 10 < (int)resp.length() && resp[p + 10] >= 'A' && resp[p + 10] <= 'Z') {
      tasterLetter = resp[p + 10];
    }
  }
  http.end();
  if (code != 200) device_log::addf("registration failed http=%d", code);
#if DBG
  Serial.printf("[NET] register name=%s letter=%c http=%d\n", deviceName.c_str(), tasterLetter, code);
#endif
  return code == 200;
}

// Minimaler Zugriff auf flaches JSON ("key":wert); der Server sendet nur ASCII ohne Escapes.
const char* jsonValue(const String& s, const char* key) {
  String pat = String("\"") + key + "\":";
  int p = s.indexOf(pat);
  if (p < 0) return nullptr;
  p += pat.length();
  while (p < (int)s.length() && s[p] == ' ') p++;
  return s.c_str() + p;
}

bool jsonSimpleString(const String& s, const char* key, char* out, size_t size) {
  if (!size) return false;
  out[0] = '\0';
  const char* v = jsonValue(s, key);
  if (!v || *v != '"') return false;
  size_t i = 0;
  for (++v; *v && *v != '"'; ++v) {
    if (*v == '\\' || static_cast<uint8_t>(*v) < 32 || i >= size - 1) return false;
    out[i++] = *v;
  }
  if (*v != '"') return false;
  out[i] = '\0';
  return true;
}

bool jsonStringValue(const String& s, const char* key) {
  const char* v = jsonValue(s, key);
  if (!v || *v != '"') return false;
  for (++v; *v; ++v) {
    if (*v == '"') return true;
    if (*v == '\\') {
      if (!*++v) return false;
    } else if (static_cast<uint8_t>(*v) < 32) {
      return false;
    }
  }
  return false;
}

bool jsonIntegerValue(const String& s, const char* key, bool allowNull,
                      long minimum, long maximum) {
  const char* v = jsonValue(s, key);
  if (!v) return false;
  if (allowNull && !strncmp(v, "null", 4)) {
    const char* end = v + 4;
    while (isspace(static_cast<unsigned char>(*end))) ++end;
    return *end == ',' || *end == '}';
  }
  char* end = nullptr;
  const long value = strtol(v, &end, 10);
  if (end == v || value < minimum || value > maximum) return false;
  while (isspace(static_cast<unsigned char>(*end))) ++end;
  return *end == ',' || *end == '}';
}

bool jsonBooleanValue(const String& s, const char* key) {
  const char* v = jsonValue(s, key);
  if (!v) return false;
  const char* end = nullptr;
  if (!strncmp(v, "true", 4)) end = v + 4;
  else if (!strncmp(v, "false", 5)) end = v + 5;
  else return false;
  while (isspace(static_cast<unsigned char>(*end))) ++end;
  return *end == ',' || *end == '}';
}

bool jsonObjectComplete(const String& s) {
  int first = 0;
  int last = s.length() - 1;
  while (first <= last && isspace(static_cast<unsigned char>(s[first]))) ++first;
  while (last >= first && isspace(static_cast<unsigned char>(s[last]))) --last;
  return first <= last && s[first] == '{' && s[last] == '}';
}

bool validLaneList(const char* text) {
  const char* p = text;
  uint8_t count = 0;
  while (*p) {
    if (count >= RoleInfo::MAX_LANES) return false;
    char* end = nullptr;
    const long number = strtol(p, &end, 10);
    if (end == p || number < 1 || number > RoleInfo::MAX_LANES || *end != ',') return false;
    p = end + 1;
    const char state = *p++;
    if (state != 'w' && state != 'r' && state != 's' && state != 'i') return false;
    if (*p++ != ',') return false;
    const long timeMs = strtol(p, &end, 10);
    if (end == p || timeMs < -1 || timeMs > INT32_MAX ||
        (state == 's' ? timeMs < 0 : timeMs != -1)) {
      return false;
    }
    p = end;
    if (*p == ';') ++p;
    else if (*p) return false;
    ++count;
  }
  return true;
}

bool validDisplayEnvelope(const String& body, char* role, size_t roleSize,
                          char* state, size_t stateSize, char* mode, size_t modeSize,
                          char* session, size_t sessionSize, char* sequence, size_t sequenceSize) {
  if (!jsonObjectComplete(body) ||
      !jsonSimpleString(body, "role", role, roleSize) ||
      !jsonSimpleString(body, "state", state, stateSize) ||
      !jsonSimpleString(body, "operating_mode", mode, modeSize) ||
      !jsonSimpleString(body, "mode_session_id", session, sessionSize) ||
      !jsonSimpleString(body, "state_seq", sequence, sequenceSize) ||
      !sequence[0]) {
    return false;
  }
  const bool validRole = !strcmp(role, "none") || !strcmp(role, "starter") ||
      !strcmp(role, "finish") || !strcmp(role, "lane") ||
      !strcmp(role, "range") || !strcmp(role, "info");
  const bool validState = !strcmp(state, "ready") || !strcmp(state, "running") ||
      !strcmp(state, "stopped") || !strcmp(state, "inactive");
  const bool validMode = !strcmp(mode, "demo") || !strcmp(mode, "official");
  const char* requiredKeys[] = {
    "lane", "run", "attempt", "demo_round", "assignable_max_lane", "allow_info",
    "elapsed_ms", "time_ms", "last_ms", "last_run", "last_attempt",
    "name", "discipline", "last_name", "max_lane", "combo", "shutdown"
  };
  for (const char* key : requiredKeys) {
    if (!jsonValue(body, key)) return false;
  }
  if (!jsonIntegerValue(body, "run", false, 0, LONG_MAX) ||
      !jsonIntegerValue(body, "attempt", false, 1, LONG_MAX) ||
      !jsonIntegerValue(body, "demo_round", false, 0, LONG_MAX) ||
      !jsonIntegerValue(body, "assignable_max_lane", false, 0, RoleInfo::MAX_LANES) ||
      !jsonIntegerValue(body, "max_lane", false, 0, RoleInfo::MAX_LANES) ||
      !jsonIntegerValue(body, "lane", true, 0, RoleInfo::MAX_LANES) ||
      !jsonIntegerValue(body, "elapsed_ms", true, 0, LONG_MAX) ||
      !jsonIntegerValue(body, "time_ms", true, 0, LONG_MAX) ||
      !jsonIntegerValue(body, "last_ms", true, 0, LONG_MAX) ||
      !jsonIntegerValue(body, "last_run", true, 0, LONG_MAX) ||
      !jsonIntegerValue(body, "last_attempt", true, 1, LONG_MAX) ||
      !jsonIntegerValue(body, "combo", false, 0, 1) ||
      !jsonBooleanValue(body, "allow_info") ||
      !jsonBooleanValue(body, "shutdown") ||
      !jsonStringValue(body, "name") ||
      !jsonStringValue(body, "discipline") ||
      !jsonStringValue(body, "last_name")) {
    return false;
  }
  if (!strcmp(role, "lane")) {
    if (!jsonIntegerValue(body, "lane", false, 1, RoleInfo::MAX_LANES)) return false;
  }
  if (!strcmp(role, "none") && !jsonStringValue(body, "pending_lane")) return false;
  if (!validRole || !validState || !validMode) return false;
  if (!strcmp(role, "starter") || !strcmp(role, "finish") || !strcmp(role, "info")) {
    char lanes[256];
    if (!jsonSimpleString(body, "lanes", lanes, sizeof(lanes)) || !validLaneList(lanes)) {
      return false;
    }
  }
  return true;
}

void recordDisplayPollFailure(const char* reason, int code) {
  displayPollFailed = true;
  ++displayPollFailureCount;
  const uint32_t now = millis();
  if (!displayFailureActive || now - lastDisplayFailureLogMs >= 5000) {
    const bool wifiUp = WiFi.status() == WL_CONNECTED;
    device_log::addf("display poll failed reason=%s wifi=%u rssi=%d http=%d count=%lu",
                     reason, wifiUp ? 1u : 0u, wifiUp ? WiFi.RSSI() : 0, code,
                     static_cast<unsigned long>(displayPollFailureCount));
    lastDisplayFailureLogMs = now;
  }
  displayFailureActive = true;
}

void recordDisplayPollSuccess() {
  displayPollFailed = false;
  if (displayFailureActive) {
    device_log::addf("display poll recovered after %lu failures",
                     static_cast<unsigned long>(displayPollFailureCount));
  }
  displayPollFailureCount = 0;
  displayFailureActive = false;
}

uint8_t cachedRole() {
  portENTER_CRITICAL(&roleMux);
  const uint8_t role = roleState.role;
  portEXIT_CRITICAL(&roleMux);
  return role;
}

int32_t jsonInt(const String& s, const char* key, int32_t fallback) {
  const char* v = jsonValue(s, key);
  if (!v || *v == 'n' || *v == '"') return fallback;  // null oder Text
  return (int32_t)atol(v);
}

bool jsonBool(const String& s, const char* key) {
  const char* v = jsonValue(s, key);
  return v && strncmp(v, "true", 4) == 0;
}

void jsonStr(const String& s, const char* key, char* out, size_t size) {
  out[0] = '\0';
  const char* v = jsonValue(s, key);
  if (!v || *v != '"') return;
  size_t i = 0;
  for (++v; *v && *v != '"' && i < size - 1; ++v) {
    if (*v >= 32 && *v < 127) {
      out[i++] = *v;
    } else if ((uint8_t)v[0] == 0xC3 && v[1] && v[1] != '"') {
      switch ((uint8_t)v[1]) {
        case 0x84: out[i++] = '\x04'; break;
        case 0x96: out[i++] = '\x05'; break;
        case 0x9C: out[i++] = '\x06'; break;
        case 0xA4: out[i++] = '\x01'; break;
        case 0xB6: out[i++] = '\x02'; break;
        case 0xBC: out[i++] = '\x03'; break;
        default: out[i++] = '?'; break;
      }
      ++v;
    } else {
      out[i++] = '?';
    }
  }
  out[i] = '\0';
}

// Holt Rolle und Anzeigedaten (GET /api/display?mac=...). Gibt die aktuelle Rolle zurueck.
uint8_t pollDisplay() {
  if (WiFi.status() != WL_CONNECTED) {
    recordDisplayPollFailure("wifi_disconnected", 0);
    return cachedRole();
  }
  char since[sizeof(displaySeq)];
  portENTER_CRITICAL(&roleMux);
  strlcpy(since, displaySeq, sizeof(since));
  portEXIT_CRITICAL(&roleMux);
  const bool longPoll = since[0] != '\0';
  HTTPClient http;
  http.setConnectTimeout(cfg::Net::HTTP_TIMEOUT_MS);
  http.setTimeout(longPoll ? cfg::Net::DISPLAY_LONG_POLL_HTTP_TIMEOUT_MS
                           : cfg::Net::HTTP_TIMEOUT_MS);
  String url = baseUrl() + "/api/display?mac=" + deviceMac;
  if (longPoll) {
    url += "&wait_ms=" + String(cfg::Net::DISPLAY_LONG_POLL_WAIT_MS) + "&since=" + since;
  }
  if (!http.begin(url)) {
    recordDisplayPollFailure("http_begin", 0);
    return cachedRole();
  }
  if (creds.key[0]) http.addHeader("X-Api-Key", creds.key);
  const int64_t requestStartedUs = esp_timer_get_time();
  int code = http.GET();
  String body = code == 200 ? http.getString() : String();
  http.end();
  forgetIp(code);
  if (code != 200) {
    recordDisplayPollFailure("http_response", code);
    return cachedRole();
  }

  char roleText[12];
  char stateText[12];
  char modeText[12];
  char responseSession[40];
  char responseSeq[sizeof(displaySeq)];
  if (!validDisplayEnvelope(body, roleText, sizeof(roleText), stateText, sizeof(stateText),
                            modeText, sizeof(modeText), responseSession,
                            sizeof(responseSession), responseSeq, sizeof(responseSeq))) {
    recordDisplayPollFailure("invalid_payload", code);
    return cachedRole();
  }
  recordDisplayPollSuccess();
  lastServerOkMs = contactTimestamp(millis());
  if (jsonBool(body, "shutdown")) {
    device_log::addf("shutdown request received");
    shutdownRequestedFlag = true;
  }
  lowBatteryPct = (uint8_t)constrain(jsonInt(body, "low_battery_pct", lowBatteryPct), 0, 100);
  int32_t shutdownMv = jsonInt(body, "battery_shutdown_mv", -1);
  if (shutdownMv == 0 || (shutdownMv >= 3000 && shutdownMv <= 4200 && shutdownMv % 10 == 0)) {
    portENTER_CRITICAL(&batteryLimitsMux);
    batteryShutdownMv = static_cast<uint16_t>(shutdownMv);
    portEXIT_CRITICAL(&batteryLimitsMux);
  } else if (shutdownMv != -1) {
    device_log::addf("invalid battery shutdown voltage");
  }
  int32_t zeroMv = jsonInt(body, "battery_zero_mv", -1);
  int32_t fullMv = jsonInt(body, "battery_full_mv", -1);
  if (zeroMv >= 2500 && fullMv <= 4500 && fullMv - zeroMv >= 100) {
    portENTER_CRITICAL(&batteryLimitsMux);
    batteryZeroMv = static_cast<uint16_t>(zeroMv);
    batteryFullMv = static_cast<uint16_t>(fullMv);
    portEXIT_CRITICAL(&batteryLimitsMux);
  } else if (zeroMv != -1 || fullMv != -1) {
    device_log::addf("invalid battery display limits");
  }

  RoleInfo r;
  r.role = !strcmp(roleText, "starter") ? RoleInfo::STARTER
         : !strcmp(roleText, "finish")  ? RoleInfo::FINISH
         : !strcmp(roleText, "lane")    ? RoleInfo::LANE
         : !strcmp(roleText, "range")   ? RoleInfo::RANGE
         : !strcmp(roleText, "info")    ? RoleInfo::INFO
                                        : RoleInfo::NONE;
  r.demoMode = !strcmp(modeText, "demo");
  strlcpy(r.modeSessionId, responseSession, sizeof(r.modeSessionId));
  jsonStr(body, "release_notice_id", r.releaseNoticeId, sizeof(r.releaseNoticeId));
  r.demoRound = static_cast<uint16_t>(constrain(jsonInt(body, "demo_round", 0), 0, 65535));
  r.assignableMaxLane = static_cast<uint8_t>(
      constrain(jsonInt(body, "assignable_max_lane", RoleInfo::MAX_LANES), 0, RoleInfo::MAX_LANES));
  r.allowInfo = !jsonValue(body, "allow_info") || jsonBool(body, "allow_info");

  bool modeChanged = false;
  bool newReleaseNotice = false;
  portENTER_CRITICAL(&modeMux);
  if (strcmp(persistedModeSessionId, r.modeSessionId) != 0 ||
      persistedDemoMode != r.demoMode) {
    strlcpy(persistedModeSessionId, r.modeSessionId, sizeof(persistedModeSessionId));
    persistedDemoMode = r.demoMode;
    modeChanged = true;
  }
  if (r.releaseNoticeId[0] && strcmp(persistedNoticeId, r.releaseNoticeId) != 0) {
    strlcpy(persistedNoticeId, r.releaseNoticeId, sizeof(persistedNoticeId));
    strlcpy(activeNoticeId, r.releaseNoticeId, sizeof(activeNoticeId));
    activeNoticeUntilMs = millis() + cfg::Timing::RELEASE_NOTICE_MS;
    newReleaseNotice = true;
  }
  r.releaseNoticeUntilMs = activeNoticeUntilMs;
  portEXIT_CRITICAL(&modeMux);
  if (modeChanged || newReleaseNotice) {
    Preferences p;
    p.begin("cred", false);
    if (modeChanged) {
      p.putString("modeSess", persistedModeSessionId);
      p.putBool("modeDemo", persistedDemoMode);
    }
    if (newReleaseNotice) p.putString("modeNotice", persistedNoticeId);
    p.end();
  }
  button::setModeContext(r.demoMode, r.modeSessionId);
  if (newReleaseNotice) {
    portENTER_CRITICAL(&modeAckMux);
    modeAckRequest.pending = true;
    strlcpy(modeAckRequest.modeSessionId, r.modeSessionId, sizeof(modeAckRequest.modeSessionId));
    strlcpy(modeAckRequest.releaseNoticeId, r.releaseNoticeId, sizeof(modeAckRequest.releaseNoticeId));
    portEXIT_CRITICAL(&modeAckMux);
  }
  r.rangeWarn = (int8_t)constrain(jsonInt(body, "rssi_warn", -75), -127, 0);
  r.rangeCrit = (int8_t)constrain(jsonInt(body, "rssi_crit", -85), -127, 0);
  r.state = !strcmp(stateText, "running")  ? RoleInfo::RUNNING
          : !strcmp(stateText, "stopped")  ? RoleInfo::STOPPED
          : !strcmp(stateText, "inactive") ? RoleInfo::INACTIVE
                                           : RoleInfo::READY;
  r.lane = (uint8_t)jsonInt(body, "lane", 0);
  r.maxLane = (uint8_t)constrain(jsonInt(body, "max_lane", 0), 0, RoleInfo::MAX_LANES);
  r.combo = jsonInt(body, "combo", 0) != 0;
  char pendingText[12];
  jsonStr(body, "pending_lane", pendingText, sizeof(pendingText));
  r.pendingLane = !strcmp(pendingText, "starter") ? RoleInfo::PENDING_STARTER
                : !strcmp(pendingText, "ziel")    ? RoleInfo::PENDING_FINISH
                : !strcmp(pendingText, "info")    ? RoleInfo::PENDING_INFO
                                                  : (uint8_t)atoi(pendingText);
  if (r.role != RoleInfo::NONE || r.pendingLane != 0) {
    portENTER_CRITICAL(&wifiProfileMux);
    manualWifiOverride = false;
    portEXIT_CRITICAL(&wifiProfileMux);
  }
  r.run = (uint16_t)jsonInt(body, "run", 0);
  r.attempt = (uint16_t)jsonInt(body, "attempt", 1);
  strlcpy(displaySeq, responseSeq, sizeof(displaySeq));
  r.elapsedMs = jsonInt(body, "elapsed_ms", 0);
  r.timeMs = jsonInt(body, "time_ms", -1);
  r.lastMs = jsonInt(body, "last_ms", -1);
  r.lastRun = (uint16_t)jsonInt(body, "last_run", 0);
  r.lastAttempt = (uint16_t)jsonInt(body, "last_attempt", 1);
  r.infoAlertCount = (uint8_t)constrain(
      jsonInt(body, "info_alert_shown", 0), 0, RoleInfo::INFO_ALERTS_MAX);
  r.infoAlertTotal = (uint8_t)constrain(jsonInt(body, "info_alert_count", 0), 0, 255);
  r.infoPiCount = (uint8_t)constrain(jsonInt(body, "info_pi_count", 0), 0, RoleInfo::INFO_PI_MAX);
  r.infoDeviceCount = (uint8_t)constrain(jsonInt(body, "info_device_count", 0), 0, 255);
  r.infoOnlineCount = (uint8_t)constrain(jsonInt(body, "info_online_count", 0), 0, 255);
  r.infoLanesDone = (uint8_t)constrain(jsonInt(body, "info_lanes_done", 0), 0, 255);
  r.infoLanesTotal = (uint8_t)constrain(jsonInt(body, "info_lanes_total", 0), 0, 255);
  for (uint8_t i = 0; i < RoleInfo::INFO_PI_MAX; ++i) {
    char key[32];
    snprintf(key, sizeof(key), "info_pi_%u_name", i + 1);
    jsonStr(body, key, r.infoPiNames[i], sizeof(r.infoPiNames[i]));
    snprintf(key, sizeof(key), "info_pi_%u_online", i + 1);
    r.infoPiOnline[i] = jsonBool(body, key);
    snprintf(key, sizeof(key), "info_pi_%u_age_s", i + 1);
    const int32_t ageS = jsonInt(body, key, -1);
    r.infoPiAgeS[i] = ageS < 0 ? 0xFFFF : (uint16_t)constrain(ageS, 0, 65534);
    snprintf(key, sizeof(key), "info_pi_%u_cpu_temp_x10", i + 1);
    r.infoPiCpuTempX10[i] = (int16_t)constrain(jsonInt(body, key, -1), -1, 32767);
    snprintf(key, sizeof(key), "info_pi_%u_cpu_percent", i + 1);
    r.infoPiCpuPercent[i] = (int16_t)constrain(jsonInt(body, key, -1), -1, 32767);
    snprintf(key, sizeof(key), "info_pi_%u_mem_percent", i + 1);
    r.infoPiMemPercent[i] = (int16_t)constrain(jsonInt(body, key, -1), -1, 32767);
  }
  for (uint8_t i = 0; i < RoleInfo::INFO_ALERTS_MAX; ++i) {
    char key[24];
    char level[12];
    snprintf(key, sizeof(key), "info_alert_%u", i + 1);
    jsonStr(body, key, r.infoAlerts[i], sizeof(r.infoAlerts[i]));
    snprintf(key, sizeof(key), "info_alert_level_%u", i + 1);
    jsonStr(body, key, level, sizeof(level));
    r.infoAlertLevels[i] = !strcmp(level, "danger") ? 2 : !strcmp(level, "warning") ? 1 : 0;
  }
  jsonStr(body, "name", r.name, sizeof(r.name));
  jsonStr(body, "discipline", r.discipline, sizeof(r.discipline));
  jsonStr(body, "last_name", r.lastName, sizeof(r.lastName));
  if (r.role == RoleInfo::STARTER || r.role == RoleInfo::FINISH ||
      r.role == RoleInfo::INFO) {
    const char* v = jsonValue(body, "lanes");
    if (v && *v == '"') {
      ++v;
      while (*v && *v != '"' && r.laneCount < RoleInfo::MAX_LANES) {
        RoleInfo::Lane& l = r.lanes[r.laneCount];
        l.number = (uint8_t)atoi(v);
        const char* c = strchr(v, ',');
        if (!c || !c[1]) break;
        l.state = c[1] == 's' ? RoleInfo::STOPPED
                : c[1] == 'r' ? RoleInfo::RUNNING
                : c[1] == 'i' ? RoleInfo::INACTIVE
                              : RoleInfo::READY;
        c = strchr(c + 1, ',');
        l.ms = c ? (int32_t)atol(c + 1) : -1;
        r.laneCount++;
        v = strchr(v, ';');
        if (!v) break;
        ++v;
      }
    }
  }
  r.recvMs = millis();

  // Neue WLAN-Daten vom Pi (Fassung = Zeitstempel); wird ueber "wv" in den Vitaldaten bestaetigt
  const char* wifiVerText = jsonValue(body, "wifi_ver");
  uint32_t wifiVer = wifiVerText ? (uint32_t)strtoul(wifiVerText, nullptr, 10) : 0;
  if (wifiVer != 0 && wifiVer != ackVer) storeWifiOffer(body, wifiVer);

  // Firmware-Angebot des Servers (nur wenn der Server dieses Update freigegeben hat)
  char offerVersion[16];
  jsonStr(body, "ota_version", offerVersion, sizeof(offerVersion));
  if (offerVersion[0] && strcmp(offerVersion, FW_VERSION) != 0) {
    portENTER_CRITICAL(&otaMux);
    strlcpy(otaOffer.version, offerVersion, sizeof(otaOffer.version));
    jsonStr(body, "ota_md5", otaOffer.md5, sizeof(otaOffer.md5));
    otaOffer.size = (uint32_t)jsonInt(body, "ota_size", 0);
    otaOffer.valid = otaOffer.size > 0 && strlen(otaOffer.md5) == 32;
    portEXIT_CRITICAL(&otaMux);
  } else {
    portENTER_CRITICAL(&otaMux);
    otaOffer.valid = false;
    portEXIT_CRITICAL(&otaMux);
  }

  portENTER_CRITICAL(&roleMux);
  if (r.role == RoleInfo::NONE && roleValid && roleState.role != RoleInfo::NONE) {
    if (!roleLossPending) {
      roleLossPending = true;
      roleNoneSinceMs = millis();
    }
    if (millis() - roleNoneSinceMs < cfg::Timing::ROLE_LOSS_GRACE_MS) {
      const uint8_t heldRole = roleState.role;
      portEXIT_CRITICAL(&roleMux);
      return heldRole;
    }
  } else {
    roleLossPending = false;
  }
  bool same = roleValid && r.role == roleState.role && r.state == roleState.state &&
              r.pendingLane == roleState.pendingLane &&
              r.demoMode == roleState.demoMode && r.demoRound == roleState.demoRound &&
              r.assignableMaxLane == roleState.assignableMaxLane && r.allowInfo == roleState.allowInfo &&
              !strcmp(r.modeSessionId, roleState.modeSessionId) &&
              !strcmp(r.releaseNoticeId, roleState.releaseNoticeId) &&
              r.releaseNoticeUntilMs == roleState.releaseNoticeUntilMs &&
              r.lane == roleState.lane && r.run == roleState.run && r.attempt == roleState.attempt &&
              r.timeMs == roleState.timeMs && r.lastMs == roleState.lastMs &&
              r.lastRun == roleState.lastRun && r.lastAttempt == roleState.lastAttempt &&
              r.infoAlertCount == roleState.infoAlertCount &&
              r.infoAlertTotal == roleState.infoAlertTotal &&
              r.infoPiCount == roleState.infoPiCount &&
              r.infoDeviceCount == roleState.infoDeviceCount &&
              r.infoOnlineCount == roleState.infoOnlineCount &&
              r.infoLanesDone == roleState.infoLanesDone &&
              r.infoLanesTotal == roleState.infoLanesTotal &&
              !memcmp(r.infoPiOnline, roleState.infoPiOnline, sizeof(r.infoPiOnline)) &&
              !memcmp(r.infoPiAgeS, roleState.infoPiAgeS, sizeof(r.infoPiAgeS)) &&
              !memcmp(r.infoPiCpuTempX10, roleState.infoPiCpuTempX10, sizeof(r.infoPiCpuTempX10)) &&
              !memcmp(r.infoPiCpuPercent, roleState.infoPiCpuPercent, sizeof(r.infoPiCpuPercent)) &&
              !memcmp(r.infoPiMemPercent, roleState.infoPiMemPercent, sizeof(r.infoPiMemPercent)) &&
              !memcmp(r.infoAlertLevels, roleState.infoAlertLevels, sizeof(r.infoAlertLevels)) &&
              !memcmp(r.infoAlerts, roleState.infoAlerts, sizeof(r.infoAlerts)) &&
              !memcmp(r.infoPiNames, roleState.infoPiNames, sizeof(r.infoPiNames)) &&
              !strcmp(r.name, roleState.name) && !strcmp(r.discipline, roleState.discipline) &&
              !strcmp(r.lastName, roleState.lastName) && r.laneCount == roleState.laneCount &&
              !memcmp(r.lanes, roleState.lanes, sizeof(r.lanes));
  r.seq = roleState.seq + (same ? 0 : 1);
  roleState = r;
  roleValid = true;
  lastValidDisplayPollStartedUs = requestStartedUs;
  portEXIT_CRITICAL(&roleMux);
#if DBG
  if (!same) {
    device_log::addf("role=%s state=%s lane=%u run=%u", roleText, stateText, r.lane, r.run);
    Serial.printf("[NET] rolle=%s state=%s bahn=%u lauf=%u\n", roleText, stateText, r.lane, r.run);
  }
#endif
  return r.role;
}

// Eine Zustellung mit Retry/Backoff.
DeliveryResult deliver(const Event& e) {
  if (WiFi.status() != WL_CONNECTED) return DeliveryResult::RETRY;
  // Der beim Druck festgehaltene Zeitstempel zaehlt: faellt der Pi aus und startet mit falscher Uhr
  // neu, springt die Taster-Uhr beim naechsten Zeitabgleich und wuerde den Druck verschieben.
  int64_t ts = e.epochMs;
  if (!e.abortRun && ts == 0) {
    const int64_t calculated = epochMsFor(e.pressUs);
    if (calculated != 0) {
      portENTER_CRITICAL(&qMux);
      for (size_t i = 0; i < qCount; i++) {
        Event& candidate = queue[(qHead + i) % cfg::Net::QUEUE_MAX];
        if (candidate.id == e.id) {
          if (candidate.epochMs == 0) candidate.epochMs = calculated;
          ts = candidate.epochMs;
          break;
        }
      }
      portEXIT_CRITICAL(&qMux);
    }
  }
  if (!e.abortRun && ts == 0) return DeliveryResult::RETRY;
  uint32_t backoff = cfg::Net::RETRY_BACKOFF_MS;
  for (int attempt = 1; attempt <= cfg::Net::RETRY_COUNT; attempt++) {
    LanePressResult laneResult = LanePressResult::UNKNOWN;
    int code = e.abortRun ? postAbortRun(e) : postTrigger(e, ts, laneResult);
    if (code == 200) {
      portENTER_CRITICAL(&qMux);
      if (e.pressUs >= lastDeliveredPressUs) {
        lastDeliveredPressUs = e.pressUs;
        lastDeliveredAtUs = esp_timer_get_time();
      }
      if (!e.abortRun && e.pressUs >= lastLaneResultPressUs) {
        lastLaneResultPressUs = e.pressUs;
        lastLaneResult = laneResult;
      }
      portEXIT_CRITICAL(&qMux);
      if (e.abortRun) {
        portENTER_CRITICAL(&qMux);
        if (abortPressUs == e.pressUs) abortResult = AbortStatus::CONFIRMED;
        portEXIT_CRITICAL(&qMux);
      }
      logLine(e.id, attempt, code, "sent");
      return DeliveryResult::SENT;
    }
    if (code == 409 && !e.abortRun) {  // Duplikat: Server kennt das Event bereits
      portENTER_CRITICAL(&qMux);
      if (e.pressUs >= lastDeliveredPressUs) {
        lastDeliveredPressUs = e.pressUs;
        lastDeliveredAtUs = esp_timer_get_time();
      }
      portEXIT_CRITICAL(&qMux);
      logLine(e.id, attempt, code, "sent");
      return DeliveryResult::SENT;
    }
    if (code >= 400 && code < 500) {
      portENTER_CRITICAL(&qMux);
      if (e.pressUs >= lastRejectedPressUs) lastRejectedPressUs = e.pressUs;
      portEXIT_CRITICAL(&qMux);
      if (e.abortRun) {
        portENTER_CRITICAL(&qMux);
        if (abortPressUs == e.pressUs) abortResult = AbortStatus::FAILED;
        portEXIT_CRITICAL(&qMux);
        logLine(e.id, attempt, code, "dropped");
        return DeliveryResult::SENT;
      }
      if (markRejected(e.id)) logLine(e.id, attempt, code, "rejected_held");
      return DeliveryResult::REJECTED;
    }
    if (attempt < cfg::Net::RETRY_COUNT) {
      logLine(e.id, attempt, code, "retried");
      vTaskDelay(pdMS_TO_TICKS(backoff));
      backoff *= 2;
    } else {
      logLine(e.id, attempt, code, "buffered");
    }
  }
  return DeliveryResult::RETRY;
}

// Zweites WLAN (Bad) ist nur aktiv, wenn eine SSID dafuer konfiguriert ist.
bool badWifiConfigured() { return creds.ssid2[0] != '\0'; }

// Taster mit Rolle oder in Bereitschaft (Tausch vorgemerkt) gehoeren ins Bad-WLAN,
// alle anderen ins Koffer-WLAN. Das gilt auch, wenn das Bad-WLAN gerade nicht erreichbar ist.
bool wantBadWifi() {
  if (!badWifiConfigured()) return false;
  portENTER_CRITICAL(&roleMux);
  const bool roleAssigned = roleValid &&
      (roleState.role != RoleInfo::NONE || roleState.pendingLane != 0);
  const bool roleNeedsBad = roleValid &&
      ((roleState.role != RoleInfo::NONE && roleState.role != RoleInfo::INFO) ||
       (roleState.pendingLane != 0 && roleState.pendingLane != RoleInfo::PENDING_INFO));
  portEXIT_CRITICAL(&roleMux);
  portENTER_CRITICAL(&wifiProfileMux);
  if (roleAssigned) {
    manualWifiOverride = false;
    portEXIT_CRITICAL(&wifiProfileMux);
    return roleNeedsBad;
  }
  const bool want = manualWifiOverride ? manualWifiTargetBad : false;
  portEXIT_CRITICAL(&wifiProfileMux);
  return want;
}

void connectProfile(bool bad, bool usePending) {
  Pending n;
  portENTER_CRITICAL(&pendMux);
  n = pend;
  portEXIT_CRITICAL(&pendMux);
  const bool np = usePending && n.valid;
  WiFi.disconnect();
  if (bad) WiFi.begin(np ? n.ssid2 : creds.ssid2, np ? n.pass2 : creds.pass2);
  else WiFi.begin(np ? n.ssid : creds.ssid, np ? n.pass : creds.pass);
}

// Feste Wartezeit zwischen Verbindungsversuchen (gewollt: alle 5 s, kein wachsender Abstand).
uint32_t wifiRetryDelay(uint8_t) { return cfg::Net::WIFI_RETRY_MS; }

bool peekModeAck(ModeAckRequest& out) {
  portENTER_CRITICAL(&modeAckMux);
  out = modeAckRequest;
  const bool pending = modeAckRequest.pending;
  portEXIT_CRITICAL(&modeAckMux);
  return pending;
}

void completeModeAck(const ModeAckRequest& sent) {
  portENTER_CRITICAL(&modeAckMux);
  if (modeAckRequest.pending &&
      !strcmp(modeAckRequest.modeSessionId, sent.modeSessionId) &&
      !strcmp(modeAckRequest.releaseNoticeId, sent.releaseNoticeId)) {
    modeAckRequest.pending = false;
  }
  portEXIT_CRITICAL(&modeAckMux);
}

bool peekManualAssignment(ManualAssignmentRequest& out) {
  portENTER_CRITICAL(&manualAssignmentMux);
  out = manualAssignmentRequest;
  const bool pending = manualAssignmentRequest.pending;
  portEXIT_CRITICAL(&manualAssignmentMux);
  return pending;
}

void completeManualAssignment(bool success) {
  portENTER_CRITICAL(&manualAssignmentMux);
  manualAssignmentRequest.pending = false;
  manualAssignmentStatusState = success ? ManualAssignmentStatus::SUCCEEDED
                                        : ManualAssignmentStatus::FAILED;
  portEXIT_CRITICAL(&manualAssignmentMux);
}

void netTask(void*) {
  uint32_t lastWifiTryMs = 0;
  uint32_t lastModeAckMs = 0;
  uint32_t lastManualAssignmentMs = 0;
  uint8_t failedTries = 0;
  bool onBadWifi = false;
  bool tryPending = false;  // gerade mit den vorgemerkten WLAN-Daten verbinden
  for (;;) {
    bool wantBad = wantBadWifi();
    if (wantBad != onBadWifi) {
      // Rollenwechsel: sofort ins passende WLAN, auch wenn es noch nicht erreichbar ist
      onBadWifi = wantBad;
      connectedProfileBad = onBadWifi;
      reregisterNow = true;
      lastWifiTryMs = millis();
      tryPending = false;
      failedTries = 0;
      connectProfile(onBadWifi, false);
#if DBG
      Serial.printf("[WIFI] wechsle ins %s-WLAN\n", onBadWifi ? "Bad" : "Koffer");
#endif
    } else if (WiFi.status() == WL_CONNECTED) {
      failedTries = 0;
      if (tryPending && millis() - lastWifiTryMs > 1500) {
        tryPending = false;
        promotePending();
#if DBG
        Serial.println("[WIFI] neue WLAN-Daten uebernommen");
#endif
      }
    } else if (millis() - lastWifiTryMs >= wifiRetryDelay(failedTries)) {
      lastWifiTryMs = millis();
      if (failedTries < 255) failedTries++;
#if DBG
      Serial.printf("[WIFI] Verbindung getrennt; neuer Verbindungsversuch (Intervall %lu ms)\n",
                    (unsigned long)cfg::Net::WIFI_RETRY_MS);
#endif
      // Klappt die Verbindung nicht, abwechselnd die alten und die vorgemerkten Daten probieren
      if (pend.valid) tryPending = !tryPending;
      else tryPending = false;
      connectProfile(onBadWifi, tryPending);
    }
    ModeAckRequest ack;
    if (WiFi.status() == WL_CONNECTED && millis() - lastModeAckMs >= 500 &&
        peekModeAck(ack)) {
      lastModeAckMs = millis();
      const int code = postModeAck(ack);
      if (code == 200 || code == 409) completeModeAck(ack);
      else if (code >= 400 && code < 500 && code != 404) completeModeAck(ack);
    }
    ManualAssignmentRequest assignment;
    if (WiFi.status() == WL_CONNECTED && millis() - lastManualAssignmentMs >= 500 &&
        peekManualAssignment(assignment)) {
      lastManualAssignmentMs = millis();
      const int code = postManualAssignment(assignment);
      if (code == 200) {
        completeManualAssignment(true);
        pollNow = true;
      } else if (code >= 400 && code < 500) {
        completeManualAssignment(false);
        device_log::addf("manual function assignment rejected http=%d", code);
      }
    }
    Event e;
    if (peek(e)) {
      const DeliveryResult result = deliver(e);
      if (result == DeliveryResult::SENT) {
        removeById(e.id);
        pollNow = true;
      } else if (result == DeliveryResult::REJECTED) {
        // Abgelehnte Events bleiben zur Pruefung erhalten, blockieren aber nicht die Queue.
      } else if (!cfg::Net::ENABLE_OFFLINE_QUEUE) {
        logLine(e.id, 0, 0, "dropped");
        removeById(e.id);
      } else {
        vTaskDelay(pdMS_TO_TICKS(cfg::Net::FLUSH_RETRY_MS));
      }
    } else {
      vTaskDelay(pdMS_TO_TICKS(5));
    }
  }
}

// Meldet das Ergebnis eines Updates an den Pi (nur Fehler; Erfolg zeigt sich an der neuen Version).
void postOtaStatus(const char* version, const char* msg) {
  HTTPClient http;
  http.setConnectTimeout(cfg::Net::HTTP_TIMEOUT_MS);
  http.setTimeout(cfg::Net::HTTP_TIMEOUT_MS);
  if (!http.begin(baseUrl() + "/api/ota-status")) return;
  http.addHeader("Content-Type", "application/json");
  if (creds.key[0]) http.addHeader("X-Api-Key", creds.key);
  char body[160];
  snprintf(body, sizeof(body), "{\"mac\":\"%s\",\"version\":\"%s\",\"ok\":false,\"msg\":\"%.60s\"}",
           deviceMac.c_str(), version, msg);
  http.POST(body);
  http.end();
}

bool takeInfoAckRequest() {
  portENTER_CRITICAL(&infoAckMux);
  const bool requested = infoAckRequested;
  infoAckRequested = false;
  portEXIT_CRITICAL(&infoAckMux);
  return requested;
}

void setInfoAckResult(InfoAckStatus status, uint8_t acknowledged) {
  portENTER_CRITICAL(&infoAckMux);
  infoAckResultState.status = status;
  infoAckResultState.acknowledged = acknowledged;
  infoAckResultState.changedMs = millis();
  portEXIT_CRITICAL(&infoAckMux);
}

void postInfoAcknowledge() {
  if (WiFi.status() != WL_CONNECTED) {
    device_log::addf("info alert acknowledgement failed: offline");
    setInfoAckResult(InfoAckStatus::FAILED, 0);
    return;
  }
  HTTPClient http;
  http.setConnectTimeout(cfg::Net::HTTP_TIMEOUT_MS);
  http.setTimeout(cfg::Net::HTTP_TIMEOUT_MS);
  if (!http.begin(baseUrl() + "/api/display/acknowledge")) {
    device_log::addf("info alert acknowledgement failed: begin");
    setInfoAckResult(InfoAckStatus::FAILED, 0);
    return;
  }
  http.addHeader("Content-Type", "application/json");
  if (creds.key[0]) http.addHeader("X-Api-Key", creds.key);
  char body[64];
  snprintf(body, sizeof(body), "{\"mac\":\"%s\"}", deviceMac.c_str());
  const int code = http.POST(body);
  forgetIp(code);
  uint8_t acknowledged = 0;
  if (code == 200) {
    const String response = http.getString();
    acknowledged = (uint8_t)constrain(jsonInt(response, "acknowledged", 0), 0, 255);
    setInfoAckResult(InfoAckStatus::SUCCEEDED, acknowledged);
    device_log::addf("info alerts acknowledged count=%u", acknowledged);
  } else {
    device_log::addf("info alert acknowledgement failed http=%d", code);
    setInfoAckResult(InfoAckStatus::FAILED, 0);
  }
  http.end();
  pollNow = true;
}

// Laedt die Firmware vom Pi, prueft MD5 und startet neu. Kehrt nur bei Fehlern zurueck.
void performOta(const OtaOffer& offer) {
  const char* err = nullptr;
  otaBusy = true;
  otaPercent = 0;
  HTTPClient http;
  http.setConnectTimeout(5000);
  http.setTimeout(8000);
  if (!http.begin(baseUrl() + "/api/firmware/download?mac=" + deviceMac)) err = "begin";
  if (!err) {
    if (creds.key[0]) http.addHeader("X-Api-Key", creds.key);
    int code = http.GET();
    int len = http.getSize();
    if (code != 200) err = "http";
    else if (len <= 0 || (uint32_t)len != offer.size) err = "groesse";
    else if (!Update.begin(offer.size)) err = "speicher";
  }
  if (!err) {
    Update.setMD5(offer.md5);
    WiFiClient* stream = http.getStreamPtr();
    uint8_t buf[1024];
    uint32_t done = 0;
    uint32_t lastData = millis();
    while (done < offer.size) {
      if (button::pending() || queued() != 0 || button::overflowed() || queueOverflowed() || triggerRejected()) {
        err = "tastendruck";
        break;
      }
      size_t avail = stream->available();
      if (!avail) {
        if (!http.connected() || millis() - lastData > 8000) { err = "abbruch"; break; }
        vTaskDelay(pdMS_TO_TICKS(2));
        continue;
      }
      size_t n = stream->readBytes(buf, min(avail, sizeof(buf)));
      if (Update.write(buf, n) != n) { err = "schreiben"; break; }
      done += n;
      lastData = millis();
      otaPercent = (uint8_t)((uint64_t)done * 100 / offer.size);
    }
    if (!err && (button::pending() || queued() != 0 || button::overflowed()
                 || queueOverflowed() || triggerRejected())) err = "tastendruck";
    if (!err && !Update.end(true)) err = "pruefsumme";
    if (err) Update.abort();
  }
  http.end();
  if (!err) {
    otaPercent = 100;
    vTaskDelay(pdMS_TO_TICKS(500));
    ESP.restart();
  }
  if (strcmp(err, "tastendruck") != 0) strlcpy(otaFailedVersion, offer.version, sizeof(otaFailedVersion));
  otaBusy = false;
  postOtaStatus(offer.version, err);
}

// Anmeldung und Vitaldaten in eigenem Task: ein haengender Request hier darf
// das Senden eines Tastendrucks nicht verzoegern.
void housekeepingTask(void*) {
  uint32_t lastVitalsMs = 0;
  uint32_t lastRegisterMs = 0;
  bool registered = false;
  for (;;) {
    if (takeInfoAckRequest()) postInfoAcknowledge();

    OtaOffer offer;
    portENTER_CRITICAL(&otaMux);
    offer = otaOffer;
    portEXIT_CRITICAL(&otaMux);
    // Nie waehrend eines laufenden Laufs oder mit ungesendeten Tastendruecken
    if (offer.valid && strcmp(offer.version, otaFailedVersion) != 0 && queued() == 0
        && !button::pending() && !button::overflowed() && !queueOverflowed() && !triggerRejected() &&
        WiFi.status() == WL_CONNECTED) {
      portENTER_CRITICAL(&roleMux);
      const bool assigned = roleValid &&
          ((roleState.role != RoleInfo::NONE && roleState.role != RoleInfo::INFO) ||
           roleState.pendingLane != 0);
      portEXIT_CRITICAL(&roleMux);
      if (!assigned) performOta(offer);
    }
    if (reregisterNow) {
      reregisterNow = false;
      registered = false;
      lastRegisterMs = 0;
    }
    if (millis() - lastRegisterMs >= (registered ? cfg::Net::REREGISTER_MS : cfg::Net::REGISTER_RETRY_MS)) {
      lastRegisterMs = millis();
      registered = registerTaster();
    }
    if (millis() - lastVitalsMs >= cfg::Net::VITALS_INTERVAL_MS) {
      lastVitalsMs = millis();
      postVitals();
    }
    vTaskDelay(pdMS_TO_TICKS(50));
  }
}

// Eigener Task nur fuer die Anzeige: wird nicht von Senden, Anmeldung oder Vitaldaten aufgehalten.
void displayTask(void*) {
  uint32_t lastPollMs = 0;
  uint8_t role = RoleInfo::NONE;
  for (;;) {
    uint32_t interval = role != RoleInfo::NONE ? cfg::Net::DISPLAY_POLL_MS
                                               : cfg::Net::DISPLAY_POLL_IDLE_MS;
    if (displayPollFailed) {
      uint32_t retryMs = cfg::Net::DISPLAY_LONG_POLL_RETRY_MS;
      for (uint32_t failure = 1;
           failure < displayPollFailureCount && retryMs < cfg::Net::DISPLAY_POLL_MS;
           ++failure) {
        retryMs *= 2;
      }
      interval = retryMs < cfg::Net::DISPLAY_POLL_MS ? retryMs : cfg::Net::DISPLAY_POLL_MS;
    } else if (displaySeq[0]) {
      interval = cfg::Net::DISPLAY_LONG_POLL_RETRY_MS;
    }
    if (pollNow || millis() - lastPollMs >= interval) {
      pollNow = false;
      lastPollMs = millis();
      role = pollDisplay();
    }
    vTaskDelay(pdMS_TO_TICKS(10));
  }
}

}  // namespace

void begin() {
  bootId = esp_random();
  loadCreds();
  button::setModeContext(persistedDemoMode, persistedModeSessionId);
  portENTER_CRITICAL(&roleMux);
  roleState.demoMode = persistedDemoMode;
  strlcpy(roleState.modeSessionId, persistedModeSessionId, sizeof(roleState.modeSessionId));
  portEXIT_CRITICAL(&roleMux);
  WiFi.mode(WIFI_STA);
  // Ohne WLAN-Energiesparen antwortet der Chip sofort statt erst im naechsten Beacon-Intervall
  WiFi.setSleep(false);
  WiFi.setAutoReconnect(true);
  // Auch WPA/WPA2-Mischbetrieb akzeptieren (sonst Abbruch mit Grund 211)
  WiFi.setMinSecurity(WIFI_AUTH_WPA_PSK);
  WiFi.onEvent([](arduino_event_id_t, arduino_event_info_t info) {
    hasSntpSync = false;
    device_log::addf("WiFi disconnected reason=%u", info.wifi_sta_disconnected.reason);
#if DBG
    Serial.printf("[WIFI] getrennt, Grund=%d (2=Auth, 15=4-Wege-Handshake, 201=SSID nicht gefunden, 202=Auth fehlgeschlagen)\n",
                  info.wifi_sta_disconnected.reason);
#endif
  }, ARDUINO_EVENT_WIFI_STA_DISCONNECTED);
  WiFi.onEvent([](arduino_event_id_t, arduino_event_info_t) {
    hasSntpSync = false;
    esp_sntp_restart();
    device_log::addf("WiFi connected rssi=%d", WiFi.RSSI());
#if DBG
    Serial.printf("[WIFI] verbunden: SSID=%s IP=%s RSSI=%d Kanal=%ld\n", WiFi.SSID().c_str(),
                  WiFi.localIP().toString().c_str(), WiFi.RSSI(), (long)WiFi.channel());
#endif
  }, ARDUINO_EVENT_WIFI_STA_GOT_IP);
  device_log::addf("WiFi connecting");
#if DBG
  Serial.printf("[WIFI] suche SSID=\"%s\" (%u Zeichen Passwort)\n", creds.ssid,
                (unsigned)strlen(creds.pass));
#endif
  // Verstecktes WLAN: alle Kanaele absuchen, bester Empfang zuerst
  WiFi.setScanMethod(WIFI_ALL_CHANNEL_SCAN);
  WiFi.setSortMethod(WIFI_CONNECT_AP_BY_SIGNAL);
  if (cfg::Net::DEVICE_MAC[0]) {
    deviceMac = cfg::Net::DEVICE_MAC;
  } else {
    // Direkt aus dem eFuse lesen; WiFi.macAddress() liefert vor dem WLAN-Start 00:..:00
    uint8_t mac[6];
    esp_read_mac(mac, ESP_MAC_WIFI_STA);
    char buf[18];
    snprintf(buf, sizeof(buf), "%02X:%02X:%02X:%02X:%02X:%02X",
             mac[0], mac[1], mac[2], mac[3], mac[4], mac[5]);
    deviceMac = buf;
  }
  // Eindeutiger Name aus den letzten drei MAC-Bytes, z. B. "T-DD:EE:01" -> "T-DDEE01"
  deviceName = cfg::Net::DEVICE_NAME[0] ? String(cfg::Net::DEVICE_NAME) : String("T-");
  if (!cfg::Net::DEVICE_NAME[0]) {
    for (size_t i = deviceMac.length() - 8; i < deviceMac.length(); ++i) {
      if (deviceMac[i] != ':') deviceName += deviceMac[i];
    }
  }
#if DBG
  Serial.printf("[NET] mac=%s name=%s\n", deviceMac.c_str(), deviceName.c_str());
#endif
  WiFi.begin(creds.ssid, creds.pass);
  // Haeufiger abgleichen als der Standard (1 h), damit die Quarz-Drift klein bleibt
  sntp_set_sync_interval(cfg::Net::NTP_SYNC_INTERVAL_MS);
  sntp_set_time_sync_notification_cb(onSntpTimeSync);
  configTime(0, 0, creds.ntp);
  xTaskCreate(netTask, "netlink", 8192, nullptr, 1, nullptr);
  xTaskCreate(displayTask, "display", 8192, nullptr, 1, nullptr);
  xTaskCreate(housekeepingTask, "housekeeping", 8192, nullptr, 1, nullptr);
}

bool enqueueEvent(int64_t pressUs, bool abortRun,
                  const bool* capturedDemoMode = nullptr,
                  const char* capturedModeSessionId = nullptr) {
  uint32_t id = ++counter;
  const int64_t epochMs = abortRun ? 0 : epochMsFor(pressUs);
  Event event{};
  event.id = id;
  event.pressUs = pressUs;
  event.abortRun = abortRun;
  event.epochMs = epochMs;
  if (capturedDemoMode) {
    event.demoMode = *capturedDemoMode;
    strlcpy(event.modeSessionId, capturedModeSessionId ? capturedModeSessionId : "",
            sizeof(event.modeSessionId));
  } else {
    portENTER_CRITICAL(&roleMux);
    const bool haveMode = roleValid && roleState.modeSessionId[0];
    if (haveMode) {
      event.demoMode = roleState.demoMode;
      strlcpy(event.modeSessionId, roleState.modeSessionId, sizeof(event.modeSessionId));
    }
    portEXIT_CRITICAL(&roleMux);
    if (!haveMode) {
      portENTER_CRITICAL(&modeMux);
      event.demoMode = persistedDemoMode;
      strlcpy(event.modeSessionId, persistedModeSessionId, sizeof(event.modeSessionId));
      portEXIT_CRITICAL(&modeMux);
    }
  }
  bool queuedOk = false;
  bool overflow = false;
  portENTER_CRITICAL(&qMux);
  if (qCount == cfg::Net::QUEUE_MAX) {
    queueOverflow = true;
    overflow = true;
  } else if (cfg::Net::ENABLE_OFFLINE_QUEUE || qCount == 0) {
    queue[(qHead + qCount) % cfg::Net::QUEUE_MAX] = event;
    qCount++;
    queuedOk = true;
  }
  portEXIT_CRITICAL(&qMux);
  if (overflow) logLine(id, 0, 0, "queue_full_rejected");
  return queuedOk;
}

bool sendTrigger(int64_t pressUs) {
  return enqueueEvent(pressUs, false);
}

bool sendTrigger(int64_t pressUs, bool demoMode, const char* modeSessionId) {
  return enqueueEvent(pressUs, false, &demoMode, modeSessionId);
}

bool sendAbortRun(int64_t pressUs) {
  portENTER_CRITICAL(&qMux);
  abortPressUs = pressUs;
  abortResult = AbortStatus::PENDING;
  portEXIT_CRITICAL(&qMux);
  const bool queued = enqueueEvent(pressUs, true);
  if (!queued) {
    portENTER_CRITICAL(&qMux);
    if (abortPressUs == pressUs) abortResult = AbortStatus::FAILED;
    portEXIT_CRITICAL(&qMux);
  }
  return queued;
}

bool sendAbortRun(int64_t pressUs, bool demoMode, const char* modeSessionId) {
  portENTER_CRITICAL(&qMux);
  abortPressUs = pressUs;
  abortResult = AbortStatus::PENDING;
  portEXIT_CRITICAL(&qMux);
  const bool queued = enqueueEvent(pressUs, true, &demoMode, modeSessionId);
  if (!queued) {
    portENTER_CRITICAL(&qMux);
    if (abortPressUs == pressUs) abortResult = AbortStatus::FAILED;
    portEXIT_CRITICAL(&qMux);
  }
  return queued;
}

bool requestManualAssignment(const char* lane) {
  if (!lane || !lane[0]) return false;
  ManualAssignmentRequest request{};
  request.pending = true;
  strlcpy(request.lane, lane, sizeof(request.lane));
  portENTER_CRITICAL(&roleMux);
  const bool haveMode = roleValid && roleState.modeSessionId[0];
  if (haveMode) {
    request.demoMode = roleState.demoMode;
    strlcpy(request.modeSessionId, roleState.modeSessionId, sizeof(request.modeSessionId));
  }
  portEXIT_CRITICAL(&roleMux);
  if (!haveMode) {
    portENTER_CRITICAL(&modeMux);
    request.demoMode = persistedDemoMode;
    strlcpy(request.modeSessionId, persistedModeSessionId, sizeof(request.modeSessionId));
    portEXIT_CRITICAL(&modeMux);
  }
  portENTER_CRITICAL(&manualAssignmentMux);
  if (manualAssignmentRequest.pending) {
    portEXIT_CRITICAL(&manualAssignmentMux);
    return false;
  }
  manualAssignmentRequest = request;
  manualAssignmentStatusState = ManualAssignmentStatus::PENDING;
  portEXIT_CRITICAL(&manualAssignmentMux);
  return true;
}

ManualAssignmentStatus manualAssignmentStatus() {
  portENTER_CRITICAL(&manualAssignmentMux);
  const ManualAssignmentStatus status = manualAssignmentStatusState;
  portEXIT_CRITICAL(&manualAssignmentMux);
  return status;
}

bool toggleWifiProfile(bool& nowBadProfile) {
  if (!badWifiConfigured()) return false;
  portENTER_CRITICAL(&wifiProfileMux);
  const bool current = manualWifiOverride ? manualWifiTargetBad : connectedProfileBad;
  manualWifiTargetBad = !current;
  manualWifiOverride = true;
  nowBadProfile = manualWifiTargetBad;
  portEXIT_CRITICAL(&wifiProfileMux);
  return true;
}

AbortStatus abortStatus(int64_t pressUs) {
  portENTER_CRITICAL(&qMux);
  AbortStatus result = abortPressUs == pressUs ? abortResult : AbortStatus::NONE;
  portEXIT_CRITICAL(&qMux);
  return result;
}

size_t queued() {
  portENTER_CRITICAL(&qMux);
  const size_t count = qCount;
  portEXIT_CRITICAL(&qMux);
  return count;
}

bool queueOverflowed() {
  portENTER_CRITICAL(&qMux);
  const bool overflow = queueOverflow;
  portEXIT_CRITICAL(&qMux);
  return overflow;
}

bool triggerRejected() {
  portENTER_CRITICAL(&qMux);
  const bool rejected = rejectedTrigger;
  portEXIT_CRITICAL(&qMux);
  return rejected;
}

void reportQueueOverflow() {
  portENTER_CRITICAL(&qMux);
  queueOverflow = true;
  portEXIT_CRITICAL(&qMux);
  device_log::addf("finish press buffer full");
}

int wifiRssi() { return WiFi.status() == WL_CONNECTED ? WiFi.RSSI() : 0; }

char letter() { return tasterLetter; }
bool shutdownRequested() { return shutdownRequestedFlag; }
uint8_t lowBatteryPercent() { return lowBatteryPct; }
uint16_t batteryShutdownLimitMv() {
  portENTER_CRITICAL(&batteryLimitsMux);
  const uint16_t shutdownMv = batteryShutdownMv;
  portEXIT_CRITICAL(&batteryLimitsMux);
  return shutdownMv;
}
void batteryDisplayLimits(uint16_t& zeroMv, uint16_t& fullMv) {
  portENTER_CRITICAL(&batteryLimitsMux);
  zeroMv = batteryZeroMv;
  fullMv = batteryFullMv;
  portEXIT_CRITICAL(&batteryLimitsMux);
}

bool otaActive(uint8_t& percent) {
  percent = otaPercent;
  return otaBusy;
}

bool requestInfoAcknowledge() {
  portENTER_CRITICAL(&infoAckMux);
  if (infoAckRequested || infoAckResultState.status == InfoAckStatus::PENDING) {
    portEXIT_CRITICAL(&infoAckMux);
    return false;
  }
  infoAckRequested = true;
  infoAckResultState.status = InfoAckStatus::PENDING;
  infoAckResultState.acknowledged = 0;
  infoAckResultState.changedMs = millis();
  portEXIT_CRITICAL(&infoAckMux);
  return true;
}

InfoAckResult infoAcknowledgeResult() {
  portENTER_CRITICAL(&infoAckMux);
  const InfoAckResult result = infoAckResultState;
  portEXIT_CRITICAL(&infoAckMux);
  return result;
}

bool roleInfo(RoleInfo& out) {
  portENTER_CRITICAL(&roleMux);
  out = roleState;
  bool ok = roleValid;
  portEXIT_CRITICAL(&roleMux);
  return ok;
}

bool roleInfoAfter(int64_t pollStartedAfterUs, RoleInfo& out) {
  portENTER_CRITICAL(&roleMux);
  const bool updated = roleValid && lastValidDisplayPollStartedUs > pollStartedAfterUs;
  if (updated) out = roleState;
  portEXIT_CRITICAL(&roleMux);
  return updated;
}

bool triggerDeliveredSince(int64_t pressUs, int64_t& deliveredAtUs) {
  portENTER_CRITICAL(&qMux);
  const bool delivered = lastDeliveredPressUs >= pressUs;
  if (delivered) deliveredAtUs = lastDeliveredAtUs;
  portEXIT_CRITICAL(&qMux);
  return delivered;
}

bool triggerRejectedSince(int64_t pressUs) {
  portENTER_CRITICAL(&qMux);
  const bool rejected = lastRejectedPressUs >= pressUs;
  portEXIT_CRITICAL(&qMux);
  return rejected;
}

LanePressResult lanePressResult(int64_t pressUs) {
  portENTER_CRITICAL(&qMux);
  const LanePressResult result = lastLaneResultPressUs == pressUs
      ? lastLaneResult : LanePressResult::UNKNOWN;
  portEXIT_CRITICAL(&qMux);
  return result;
}

bool serverOnline() {
  const uint32_t ok = lastServerOkMs;
  return contactIsRecent(ok, millis(), cfg::Timing::OFFLINE_AFTER_MS);
}

bool wifiConnected() {
  return WiFi.status() == WL_CONNECTED;
}

bool piReachable() {
  const uint32_t contact = lastPiContactMs;
  return contactIsRecent(contact, millis(), cfg::Timing::OFFLINE_AFTER_MS);
}

uint8_t wifiLevel() {
  if (WiFi.status() != WL_CONNECTED) return 0;
  int rssi = WiFi.RSSI();
  if (rssi >= -55) return 4;
  if (rssi >= -65) return 3;
  if (rssi >= -75) return 2;
  return 1;
}

}  // namespace netlink
