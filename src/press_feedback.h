#pragma once

#include <stdint.h>

class PressFeedback {
 public:
  enum class Kind : uint8_t { PRESS, START, STOP, START_PENDING, STOP_PENDING, START_WAITING, START_PHASE };
  enum class LaneResult : uint8_t { UNKNOWN, START_WAITING, START_PHASE, STOP };

  static constexpr Kind laneOnlineKind(bool ready, bool running, bool previewChanged) {
    return ready ? Kind::START_WAITING
         : running ? (previewChanged ? Kind::STOP_PENDING : Kind::START_PENDING)
         : Kind::PRESS;
  }

  static constexpr LaneResult laneReceipt(const char* reason, bool hasPress) {
    if (reason) {
      return equal(reason, "run_not_started") || equal(reason, "next_run_not_started")
          ? LaneResult::START_WAITING
          : equal(reason, "stop_lockout") || equal(reason, "start_deviation")
              ? LaneResult::START_PHASE : LaneResult::UNKNOWN;
    }
    return hasPress ? LaneResult::STOP : LaneResult::UNKNOWN;
  }

  constexpr void begin(Kind kind, int64_t pressUs) {
    kind_ = kind;
    pressUs_ = pressUs;
    active_ = true;
    visible_ = false;
  }

  constexpr void shown(uint32_t nowMs) {
    visible_ = true;
    shownAtMs_ = nowMs;
  }

  constexpr void hidden() { visible_ = false; }
  constexpr void updateKind(Kind kind) {
    if (kind_ != kind) {
      kind_ = kind;
      visible_ = false;
    }
  }
  constexpr void clear() { active_ = false; }
  constexpr bool active() const { return active_; }
  constexpr bool visible() const { return visible_; }
  constexpr Kind kind() const { return kind_; }
  constexpr int64_t pressUs() const { return pressUs_; }

  constexpr bool canDismiss(uint32_t nowMs, bool viewReady) const {
    return active_ && visible_ && viewReady &&
        static_cast<uint32_t>(nowMs - shownAtMs_) >= 1000;
  }

 private:
  static constexpr bool equal(const char* a, const char* b) {
    while (*a && *a == *b) {
      ++a;
      ++b;
    }
    return *a == *b;
  }

  Kind kind_ = Kind::PRESS;
  int64_t pressUs_ = 0;
  uint32_t shownAtMs_ = 0;
  bool active_ = false;
  bool visible_ = false;
};
