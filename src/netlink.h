#pragma once

#include <Arduino.h>
#include "press_feedback.h"

// WLAN-Schnittstelle zum Pi (POST /api/triggers). Senden laeuft in einem
// eigenen Task, loop() blockiert nie.
namespace netlink {

void begin();
// Legt einen Trigger in die Warteschlange (nicht blockierend).
// Gibt false zurueck, wenn der Trigger nicht in die Warteschlange aufgenommen wurde.
// pressUs: esp_timer-Zeit (Mikrosekunden) des Tastendrucks.
bool sendTrigger(int64_t pressUs);
bool sendTrigger(int64_t pressUs, bool demoMode, const char* modeSessionId);
// Legt die Anforderung zum Abbrechen und Wiederholen des aktuellen Laufs in die Warteschlange.
bool sendAbortRun(int64_t pressUs);
bool sendAbortRun(int64_t pressUs, bool demoMode, const char* modeSessionId);
// Stellt eine lokale Funktionsauswahl beim Pi vor und wartet auf die Synchronisierung.
bool requestManualAssignment(const char* lane);
enum class ManualAssignmentStatus : uint8_t { IDLE, PENDING, SUCCEEDED, FAILED };
ManualAssignmentStatus manualAssignmentStatus();
bool triggerDeliveredSince(int64_t pressUs, int64_t& deliveredAtUs);
bool triggerRejectedSince(int64_t pressUs);
using LanePressResult = PressFeedback::LaneResult;
LanePressResult lanePressResult(int64_t pressUs);
// Wechselt zwischen den konfigurierten WLAN-Profilen, nur fuer unzugewiesene Taster.
bool toggleWifiProfile(bool& nowBadProfile);
enum class AbortStatus : uint8_t { NONE, PENDING, CONFIRMED, FAILED };
AbortStatus abortStatus(int64_t pressUs);
size_t queued();
bool queueOverflowed();
bool triggerRejected();
void reportQueueOverflow();
// false, wenn seit einigen Sekunden kein gueltiger Anzeigestatus vom Pi vorliegt.
bool serverOnline();
bool wifiConnected();
bool piReachable();
// 0 = nicht verbunden, 1..4 = Signalstaerke
uint8_t wifiLevel();
// Signalstaerke in dBm (0, wenn nicht verbunden)
int wifiRssi();
// Vom Server vergebener Buchstabe (A-L); '?' bis zur Anmeldung
char letter();
bool shutdownRequested();
// Akkuwarnung vom Pi: Schwelle in Prozent (0 = aus) und kritische Abschaltspannung in mV (0 = aus)
uint8_t lowBatteryPercent();
uint16_t batteryShutdownLimitMv();
void batteryDisplayLimits(uint16_t& zeroMv, uint16_t& fullMv);
// true, solange ein Firmware-Update vom Pi laeuft; percent = Fortschritt 0..100
bool otaActive(uint8_t& percent);
enum class InfoAckStatus : uint8_t { IDLE, PENDING, SUCCEEDED, FAILED };
struct InfoAckResult {
  InfoAckStatus status = InfoAckStatus::IDLE;
  uint8_t acknowledged = 0;
  uint32_t changedMs = 0;
};
bool requestInfoAcknowledge();
InfoAckResult infoAcknowledgeResult();

// Anzeigedaten der Rolle (Starter/Bahn), vom Server per GET /api/display geholt.
struct RoleInfo {
  enum Role : uint8_t { NONE = 0, STARTER = 1, LANE = 2, FINISH = 3, RANGE = 4, INFO = 5 };
  enum State : uint8_t { READY = 0, RUNNING = 1, STOPPED = 2, INACTIVE = 3 };
  static constexpr uint8_t MAX_LANES = 10;
  static constexpr uint8_t INFO_ALERTS_MAX = 4;
  static constexpr uint8_t INFO_PI_MAX = 2;
  uint8_t role = NONE;
  // Vom Taster selbst gesetzt, solange der Pi nicht erreichbar ist (lokale Uhr statt Serverdaten).
  // Beim Ziel zaehlt laneCount dann die noch nicht gesendeten Zeitnahmen.
  bool offline = false;
  uint8_t maxLane = 0;  // hoechste Bahn im Wettkampf (Startkarten)
  bool combo = false;   // Starter ist zugleich Zieleinlauf
  // Funktest (Rolle RANGE): Signalstaerke in dBm, ab der gelb bzw. rot gewarnt wird
  int8_t rangeWarn = -75;
  int8_t rangeCrit = -85;
  // Bereitschaft: Tausch vorgemerkt, 0 = keiner, 1..N = Bahn, PENDING_STARTER = Starter, PENDING_FINISH = Zieleinlauf
  static constexpr uint8_t PENDING_STARTER = 255;
  static constexpr uint8_t PENDING_FINISH = 254;
  static constexpr uint8_t PENDING_INFO = 253;
  uint8_t pendingLane = 0;
  uint8_t assignableMaxLane = MAX_LANES;
  bool allowInfo = true;
  bool demoMode = false;
  uint16_t demoRound = 0;
  char modeSessionId[40] = "";
  char releaseNoticeId[40] = "";
  uint32_t releaseNoticeUntilMs = 0;
  uint8_t state = READY;
  uint8_t lane = 0;
  uint16_t run = 0;
  uint16_t attempt = 1;
  int32_t elapsedMs = 0;  // Laufzeit zum Empfangszeitpunkt (nur RUNNING)
  int32_t timeMs = -1;    // gestoppte Zeit, -1 = keine
  uint32_t recvMs = 0;    // millis() beim Empfang
  int32_t lastMs = -1;    // letzte abgeschlossene Zeit, -1 = keine
  uint16_t lastRun = 0;
  uint16_t lastAttempt = 1;
  uint8_t infoAlertCount = 0;
  uint8_t infoAlertTotal = 0;
  uint8_t infoPiCount = 0;
  uint8_t infoDeviceCount = 0;
  uint8_t infoOnlineCount = 0;
  uint8_t infoLanesDone = 0;
  uint8_t infoLanesTotal = 0;
  bool infoPiOnline[INFO_PI_MAX] = {};
  uint16_t infoPiAgeS[INFO_PI_MAX] = {0xFFFF, 0xFFFF};
  int16_t infoPiCpuTempX10[INFO_PI_MAX] = {-1, -1};
  int16_t infoPiCpuPercent[INFO_PI_MAX] = {-1, -1};
  int16_t infoPiMemPercent[INFO_PI_MAX] = {-1, -1};
  uint8_t infoAlertLevels[INFO_ALERTS_MAX] = {};
  char infoAlerts[INFO_ALERTS_MAX][81] = {};
  char infoPiNames[INFO_PI_MAX][16] = {};
  uint32_t seq = 0;       // zaehlt hoch, wenn sich der Inhalt (ausser der Uhr) aendert
  char name[32] = "";
  char discipline[32] = "";
  char lastName[32] = "";
  // Nur Starter: Bahnen des Laufs
  struct Lane {
    uint8_t number;
    uint8_t state;  // READY = wartet, RUNNING = laeuft, STOPPED = gestoppt, INACTIVE = inaktiv
    int32_t ms;     // nur bei STOPPED
  };
  uint8_t laneCount = 0;
  Lane lanes[MAX_LANES] = {};
};

// Kopie der letzten Anzeigedaten; false, solange noch keine Antwort kam.
bool roleInfo(RoleInfo& out);
bool roleInfoAfter(int64_t pollStartedAfterUs, RoleInfo& out);

}  // namespace netlink
