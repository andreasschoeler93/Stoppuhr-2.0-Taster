#pragma once

#include <stdint.h>

class PressFeedback {
 public:
  enum class Kind : uint8_t { PRESS, START, STOP };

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
  Kind kind_ = Kind::PRESS;
  int64_t pressUs_ = 0;
  uint32_t shownAtMs_ = 0;
  bool active_ = false;
  bool visible_ = false;
};
