#pragma once

#include <Arduino.h>

// Zugangsdaten stehen in src/secrets.h (nicht im Repository, siehe
// src/secrets.example.h). Ohne diese Datei gelten die Platzhalter unten.
#if __has_include("secrets.h")
#include "secrets.h"
// Gesetzt, wenn die Zugangsdaten aus secrets.h stammen (nicht aus einem Build ohne Zugangsdaten)
#define HAVE_SECRETS 1
#else
#define HAVE_SECRETS 0
#endif
#ifndef SECRET_WIFI_SSID
#define SECRET_WIFI_SSID "Stoppuhr"
#endif
#ifndef SECRET_WIFI_PASS
#define SECRET_WIFI_PASS ""
#endif
#ifndef SECRET_WIFI2_SSID
#define SECRET_WIFI2_SSID ""
#endif
#ifndef SECRET_WIFI2_PASS
#define SECRET_WIFI2_PASS ""
#endif
#ifndef SECRET_PI_IP
#define SECRET_PI_IP "192.168.178.50"
#endif
#ifndef SECRET_API_KEY
#define SECRET_API_KEY ""
#endif
// Zeitquelle (SNTP). Standard: der Pi. Fuer Tests am PC z. B. "pool.ntp.org".
#ifndef SECRET_NTP_SERVER
#define SECRET_NTP_SERVER SECRET_PI_IP
#endif

// Versionsschema: MAJOR.MINOR.PATCH (siehe README)
#define FW_VERSION_MAJOR 0
#define FW_VERSION_MINOR 25
#define FW_VERSION_PATCH 10
#define FW_STR_(x) #x
#define FW_STR(x) FW_STR_(x)
#define FW_VERSION "v" FW_STR(FW_VERSION_MAJOR) "." FW_STR(FW_VERSION_MINOR) "." FW_STR(FW_VERSION_PATCH)

// 1: serielle Debug-Ausgabe
#define DBG 1
// 1: Akku-Rohwerte klein auf dem Display anzeigen (zur Fehlersuche)
#define VBAT_SCREEN_DEBUG 0

namespace cfg {

struct Pins {
  static constexpr int SCLK = 4;
  static constexpr int MOSI = 5;
  static constexpr int CS = 3;
  static constexpr int DC = 43;
  static constexpr int RST = -1;
  static constexpr int BUTTON = 9;
  static constexpr int PIEZO = 8;
  static constexpr int I2C_SDA = 6;
  static constexpr int I2C_SCL = 7;
  static constexpr int VBAT_ADC = 1;
  static constexpr int MEAS_EN = 2;
  static constexpr int HOLD = 44;
};

struct Screen {
  static constexpr int W = 240;
  static constexpr int H = 280;
  static constexpr int SAFE = 14;
  static constexpr int BOTTOM_H = 20;
};

static constexpr uint16_t rgb565(uint8_t r, uint8_t g, uint8_t b) {
  return ((uint16_t)(r & 0xF8) << 8) | ((uint16_t)(g & 0xFC) << 3) | (uint16_t)(b >> 3);
}

struct Colors {
  static constexpr uint16_t PREP_BG = rgb565(20, 60, 180);
  static constexpr uint16_t SPLASH = rgb565(12, 18, 40);
  static constexpr uint16_t SUB = rgb565(180, 180, 180);
  static constexpr uint16_t GREY = 0xBDF7;
  static constexpr uint16_t WHITE = 0xFFFF;
  // Rollenansichten
  static constexpr uint16_t ROLE_START = rgb565(170, 30, 30);
  static constexpr uint16_t ROLE_FINISH = rgb565(120, 40, 160);
  static constexpr uint16_t ROLE_READY = rgb565(20, 60, 180);
  static constexpr uint16_t ROLE_RUNNING = rgb565(0, 130, 0);
  static constexpr uint16_t ROLE_STOPPED = rgb565(70, 70, 85);
  // Schriftfarbe einer gestoppten Zeit
  static constexpr uint16_t TIME_STOPPED = rgb565(255, 215, 0);
};

struct Layout {
  static constexpr int VITAL_SHIFT_DOWN = 6;
  static constexpr int WIFI_BARS_Y = Screen::H - 4;
  static constexpr int WIFI_LEFT_X = Screen::W - Screen::SAFE - 36;
  static constexpr int BAT_W = 28;
  static constexpr int BAT_H = 14;
  static constexpr int BAT_GAP_WIFI = 8;
  static constexpr int BAT_X = WIFI_LEFT_X - BAT_GAP_WIFI - BAT_W;
  static constexpr int BAT_Y = WIFI_BARS_Y - 2;
  static constexpr int ASSIGN_PCT_BASELINE_Y = 80;
  static constexpr int ASSIGN_LETTER_BASELINE_Y = 145;
  // Rollenansichten (Start / Bahn)
  static constexpr int ROLE_HEADER_Y = 34;
  static constexpr int ROLE_TIME_BASELINE_Y = 100;
  static constexpr int ROLE_TIME_BAND_TOP = 60;
  static constexpr int ROLE_TIME_BAND_H = 54;
  static constexpr int ROLE_NAME_Y = 136;
  static constexpr int ROLE_DISCIPLINE_Y = 156;
  static constexpr int ROLE_SEPARATOR_Y = 166;
  static constexpr int ROLE_LAST_LABEL_Y = 186;
  static constexpr int ROLE_LAST_TIME_Y = 212;
  static constexpr int ROLE_LAST_META_Y = 232;
  // Starter: Bahnliste (nur Ziffer und Zeit je Zeile)
  static constexpr int STARTER_LIST_TOP = 44;
  static constexpr int STARTER_LIST_BOTTOM = 238;
};

struct Timing {
  static constexpr uint32_t DEBOUNCE_MS = 40;
  static constexpr uint32_t FUNCTION_SHORT_PRESS_MAX_MS = 2000;
  static constexpr uint32_t FUNCTION_CONFIRM_MS = 5000;
  static constexpr uint32_t WIFI_TRIPLE_CLICK_WINDOW_MS = 800;
  static constexpr uint32_t RELEASE_NOTICE_MS = 10000;
  static constexpr uint32_t FUNCTION_HOLD_FEEDBACK_MS = 1000;
  static constexpr uint32_t INFO_ACK_LONG_PRESS_MS = 2000;
  static constexpr uint32_t STARTER_LONG_PRESS_MS = 5000;
  static constexpr uint32_t STARTER_HOLD_WARNING_MS = 1000;
  // So lange zeigt die Bahn die selbst gemessene Stoppzeit, bis der Server sie bestaetigt
  static constexpr uint32_t SPLASH_MS = 5000;
  static constexpr uint32_t AHT_POLL_MS = 2000;
  static constexpr uint8_t AHT_FAIL_REINIT_AFTER = 3;
  static constexpr uint8_t AHT_FAIL_CLEAR_AFTER = 5;
  static constexpr uint32_t VBAT_POLL_MS = 5000;
  static constexpr uint32_t VBAT_SETTLE_MS = 5;
  static constexpr uint8_t VBAT_SAMPLE_COUNT = 8;
  // Akkuwarnung: erst nach mehreren aufeinanderfolgenden Messungen unter der Schwelle.
  static constexpr uint8_t LOW_BATTERY_PERCENT = 10;
  static constexpr uint8_t LOW_BATTERY_CONFIRM_SAMPLES = 3;
  static constexpr uint8_t LOW_BATTERY_RECOVERY_MARGIN_PERCENT = 2;
  static constexpr uint8_t LOW_BATTERY_RECOVERY_SAMPLES = 3;
  // Kritische Spannung muss fuer diese Dauer bestaetigt sein, bevor abgeschaltet wird.
  static constexpr uint32_t BATTERY_SHUTDOWN_CONFIRM_MS = 15UL * 1000UL;
  static constexpr uint32_t LOW_BATTERY_BEEP_INTERVAL_MS = 5000;
  // Dauer einer sichtbaren bzw. ausgeblendeten Blinkphase.
  static constexpr uint32_t LOW_BATTERY_BLINK_MS = 500;
  // Laufende Uhr in den Rollenansichten: nur das Zeitfeld wird so oft neu uebertragen
  static constexpr uint32_t ROLE_CLOCK_MS = 60;
  // Kurze Rollen-Aussetzer nicht sofort als Buchstaben-/Zuordnungsansicht anzeigen
  static constexpr uint32_t ROLE_LOSS_GRACE_MS = 1000;
  // Pi gilt als ausgefallen, wenn so lange keine Anzeigedaten mehr kamen; danach laeuft eine lokale Uhr
  static constexpr uint32_t OFFLINE_AFTER_MS = 3000;
  // Offline: ein zweiter Druck so kurz nach dem Start stoppt die lokale Uhr nicht (wie die Stopp-Sperre des Pi)
  static constexpr uint32_t OFFLINE_STOP_LOCKOUT_MS = 5000;
  // Starter offline: ein zweiter Druck davor gilt als Prellen (wie am Pi)
  static constexpr uint32_t OFFLINE_STARTER_STOP_MIN_MS = 1500;
};

// Schnittstelle zum Pi (nur internes WLAN/LAN, siehe README "Taster <-> Pi Schnittstelle")
struct Net {
  static constexpr uint8_t MODE_PROTOCOL_VERSION = 1;
  // Das WLAN des Pi ist versteckt und passwortgeschuetzt (Werte aus secrets.h)
  static constexpr const char* WIFI_SSID = SECRET_WIFI_SSID;
  static constexpr const char* WIFI_PASS = SECRET_WIFI_PASS;
  // Zweites WLAN (Bad) fuer Taster mit Rolle; leere SSID = Einzel-WLAN wie bisher
  static constexpr const char* WIFI2_SSID = SECRET_WIFI2_SSID;
  static constexpr const char* WIFI2_PASS = SECRET_WIFI2_PASS;
  // Statische Pi-IP (kein DNS noetig); auch als NTP-Quelle fuer den Zeitstempel
  static constexpr const char* PI_HOST = SECRET_PI_IP;
  static constexpr uint16_t PI_PORT = 1999;
  static constexpr const char* NTP_SERVER = SECRET_NTP_SERVER;
  static constexpr uint32_t NTP_SYNC_INTERVAL_MS = 30000;
  static constexpr uint32_t NTP_SYNC_MAX_AGE_MS = 60000;
  // Leer: MAC des ESP32 wird verwendet
  static constexpr const char* DEVICE_MAC = "";
  // Anzeigename im Server; leer = "T-" + letzte 3 MAC-Bytes
  static constexpr const char* DEVICE_NAME = "";
  static constexpr uint32_t REGISTER_RETRY_MS = 5000;
  static constexpr uint32_t REREGISTER_MS = 60000;
  // Abfrage der Anzeigedaten (GET /api/display): ohne Rolle alle 1 s
  static constexpr uint32_t DISPLAY_POLL_MS = 2000;
  static constexpr uint32_t DISPLAY_POLL_IDLE_MS = 1000;
  static constexpr uint32_t DISPLAY_LONG_POLL_WAIT_MS = 1500;
  static constexpr uint32_t DISPLAY_LONG_POLL_RETRY_MS = 250;
  static constexpr uint32_t DISPLAY_LONG_POLL_HTTP_TIMEOUT_MS = 2500;
  // Leer: kein X-Api-Key-Header
  static constexpr const char* API_KEY = SECRET_API_KEY;
  static constexpr uint32_t HTTP_TIMEOUT_MS = 1000;
  static constexpr uint8_t RETRY_COUNT = 3;
  static constexpr uint32_t RETRY_BACKOFF_MS = 100;
  static constexpr bool ENABLE_OFFLINE_QUEUE = true;
  static constexpr size_t QUEUE_MAX = 128;
  static constexpr uint32_t TRIGGER_MIN_INTERVAL_MS = 300;
  static constexpr uint32_t FLUSH_RETRY_MS = 500;
  static constexpr uint32_t VITALS_INTERVAL_MS = 10000;
  // Bei getrenntem WLAN alle 5 s einen neuen Verbindungsversuch starten.
  static constexpr uint32_t WIFI_RETRY_MS = 5000;
};

// Kalibrierfaktor Akku-Spannungsteiler: Akkuspannung = ADC-Spannung * VBAT_SCALE
static constexpr float VBAT_SCALE = 2.382f;

}  // namespace cfg
