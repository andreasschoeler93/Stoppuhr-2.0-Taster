#include "button.h"

#include "config.h"

namespace button {
namespace {

// Zeitstempel kommt direkt aus der Flanke (Interrupt), nicht aus dem loop().
// Mehrere schnell aufeinanderfolgende Druecke bleiben in einem Ringpuffer erhalten.
constexpr uint8_t QUEUE_SIZE = 16;
volatile int64_t lastEdgeUs = 0;
volatile int64_t pressedSinceUs = 0;
volatile int64_t queue[QUEUE_SIZE];
volatile bool queueDemoMode[QUEUE_SIZE];
volatile char queueModeSessionId[QUEUE_SIZE][40];
volatile uint8_t head = 0;
volatile uint8_t count = 0;
volatile int64_t releasePress[QUEUE_SIZE];
volatile int64_t releaseAt[QUEUE_SIZE];
volatile uint8_t releaseHead = 0;
volatile uint8_t releaseCount = 0;
volatile bool overflow = false;
bool currentDemoMode = false;
char currentModeSessionId[40] = "";
portMUX_TYPE mux = portMUX_INITIALIZER_UNLOCKED;

// Eine fallende Flanke zaehlt nur nach Ruhe auf der Leitung (Entprellung);
// jede Flanke, auch das Loslassen, startet die Ruhezeit neu.
void IRAM_ATTR onEdge() {
  int64_t now = esp_timer_get_time();
  bool low = digitalRead(cfg::Pins::BUTTON) == LOW;
  portENTER_CRITICAL_ISR(&mux);
  if (low && now - lastEdgeUs >= (int64_t)cfg::Timing::DEBOUNCE_MS * 1000) {
    pressedSinceUs = now;
    if (count < QUEUE_SIZE) {
      const uint8_t index = (head + count) % QUEUE_SIZE;
      queue[index] = now;
      queueDemoMode[index] = currentDemoMode;
      for (uint8_t i = 0; i < sizeof(currentModeSessionId); i++) {
        queueModeSessionId[index][i] = currentModeSessionId[i];
        if (!currentModeSessionId[i]) break;
      }
      count = count + 1;
    } else {
      overflow = true;
    }
  } else if (!low) {
    if (pressedSinceUs) {
      if (releaseCount < QUEUE_SIZE) {
        const uint8_t index = (releaseHead + releaseCount) % QUEUE_SIZE;
        releasePress[index] = pressedSinceUs;
        releaseAt[index] = now;
        releaseCount = releaseCount + 1;
      } else {
        overflow = true;
      }
    }
    pressedSinceUs = 0;
  }
  lastEdgeUs = now;
  portEXIT_CRITICAL_ISR(&mux);
}

}  // namespace

void begin() {
  pinMode(cfg::Pins::BUTTON, INPUT_PULLUP);
  attachInterrupt(digitalPinToInterrupt(cfg::Pins::BUTTON), onEdge, CHANGE);
}

void setModeContext(bool demoMode, const char* modeSessionId) {
  portENTER_CRITICAL(&mux);
  currentDemoMode = demoMode;
  strlcpy(currentModeSessionId, modeSessionId ? modeSessionId : "",
          sizeof(currentModeSessionId));
  portEXIT_CRITICAL(&mux);
}

bool pressed(int64_t* pressTimeUs) {
  PressEvent event;
  const bool hit = pressed(&event);
  if (hit && pressTimeUs) *pressTimeUs = event.pressTimeUs;
  return hit;
}

bool pressed(PressEvent* event) {
  bool hit = false;
  portENTER_CRITICAL(&mux);
  if (count > 0) {
    if (event) {
      event->pressTimeUs = queue[head];
      event->demoMode = queueDemoMode[head];
      for (uint8_t i = 0; i < sizeof(event->modeSessionId); i++) {
        event->modeSessionId[i] = queueModeSessionId[head][i];
        if (!queueModeSessionId[head][i]) break;
      }
    }
    head = (head + 1) % QUEUE_SIZE;
    count = count - 1;
    hit = true;
  }
  portEXIT_CRITICAL(&mux);
  return hit;
}

bool released(int64_t* pressTimeUs, int64_t* releaseTimeUs) {
  bool hit = false;
  portENTER_CRITICAL(&mux);
  if (releaseCount > 0) {
    if (pressTimeUs) *pressTimeUs = releasePress[releaseHead];
    if (releaseTimeUs) *releaseTimeUs = releaseAt[releaseHead];
    releaseHead = (releaseHead + 1) % QUEUE_SIZE;
    releaseCount = releaseCount - 1;
    hit = true;
  }
  portEXIT_CRITICAL(&mux);
  return hit;
}

bool pending() {
  portENTER_CRITICAL(&mux);
  const bool result = count != 0;
  portEXIT_CRITICAL(&mux);
  return result;
}

bool overflowed() {
  portENTER_CRITICAL(&mux);
  const bool result = overflow;
  portEXIT_CRITICAL(&mux);
  return result;
}

bool down() {
  return digitalRead(cfg::Pins::BUTTON) == LOW;
}

int64_t downSinceUs() {
  portENTER_CRITICAL(&mux);
  const int64_t result = pressedSinceUs;
  portEXIT_CRITICAL(&mux);
  return result;
}

}  // namespace button
