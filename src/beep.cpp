#include "beep.h"

#include <atomic>
#include "config.h"

namespace beep {
namespace {

constexpr uint8_t RES = 10;
constexpr uint16_t FREQ_CLICK = 2700;
constexpr uint16_t DUR_CLICK_MS = 100;
// Dumpfer Ton fuer Signale vom Server (Lauf gestartet / Bahn gestoppt)
constexpr uint16_t FREQ_DULL = 1200;
constexpr uint16_t DUR_DULL_MS = 110;
constexpr uint16_t FREQ_LOW_BATTERY = 1800;
constexpr uint16_t DUR_LOW_BATTERY_MS = 180;
// Lauf abgebrochen: drei lange Pieptoene mit Pause
constexpr uint16_t FREQ_ABORT = 2400;
constexpr uint16_t DUR_ABORT_MS = 450;
constexpr uint16_t GAP_ABORT_MS = 200;
constexpr uint16_t FREQ_RELEASE = 3000;
constexpr uint16_t DUR_RELEASE_MS = 180;
bool ok = false;
std::atomic<bool> normalSounds{true};
uint32_t offAt = 0;
uint8_t abortLeft = 0;      // noch zu spielende Toene
uint32_t abortNextAt = 0;   // Start des naechsten Tons
uint8_t releaseLeft = 0;
uint32_t releaseNextAt = 0;

void play(uint16_t freq, uint16_t durMs) {
  if (!ok) return;
  ledcDetach(cfg::Pins::PIEZO);
  ok = ledcAttach(cfg::Pins::PIEZO, freq, RES);
  if (!ok) return;
  ledcWrite(cfg::Pins::PIEZO, (uint16_t)((1U << RES) * 0.50f));
  offAt = millis() + durMs;
}

}  // namespace

void begin() {
  pinMode(cfg::Pins::PIEZO, OUTPUT);
  digitalWrite(cfg::Pins::PIEZO, LOW);
  ok = ledcAttach(cfg::Pins::PIEZO, FREQ_CLICK, RES);
  if (ok) ledcWrite(cfg::Pins::PIEZO, 0);
#if DBG
  Serial.printf("[BEEP] ledcAttach=%s\n", ok ? "OK" : "FAIL");
#endif
}

void setNormalSounds(bool enabled) { normalSounds.store(enabled); }

void click() { if (normalSounds.load()) play(FREQ_CLICK, DUR_CLICK_MS); }

void dull() { if (normalSounds.load()) play(FREQ_DULL, DUR_DULL_MS); }

void lowBattery() { play(FREQ_LOW_BATTERY, DUR_LOW_BATTERY_MS); }

void abortRun() {
  abortLeft = 3;
  abortNextAt = millis();
}

void releaseNotice() {
  releaseLeft = 3;
  releaseNextAt = millis();
}

void shutdownWarning() {
  abortLeft = 3;
  abortNextAt = millis();
}

void shutdownCountdown() { play(FREQ_ABORT, DUR_ABORT_MS); }

void tick() {
  if (releaseLeft && !offAt && (int32_t)(millis() - releaseNextAt) >= 0) {
    play(FREQ_RELEASE, DUR_RELEASE_MS);
    releaseLeft--;
    releaseNextAt = millis() + DUR_RELEASE_MS + 120;
  }
  if (abortLeft && !offAt && (int32_t)(millis() - abortNextAt) >= 0) {
    play(FREQ_ABORT, DUR_ABORT_MS);
    abortLeft--;
    abortNextAt = millis() + DUR_ABORT_MS + GAP_ABORT_MS;
  }
  if (ok && offAt && (int32_t)(millis() - offAt) >= 0) {
    ledcWrite(cfg::Pins::PIEZO, 0);
    offAt = 0;
  }
}

}  // namespace beep
