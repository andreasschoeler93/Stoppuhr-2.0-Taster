#pragma once

#include <Arduino.h>

#include "netlink.h"

namespace manual_setup {

class Controller {
 public:
  void handleHold(int64_t pressUs, int64_t nowUs, const netlink::RoleInfo& role);
  void handleRelease(int64_t pressUs, int64_t releaseUs, const netlink::RoleInfo& role);
  void expireClicks(int64_t nowUs);
  void leaveUnassignedMode();

  bool selectionActive() const;
  void selectedFunction(const netlink::RoleInfo& role, char* function, size_t functionSize,
                        char* label, size_t labelSize) const;

  bool wifiFeedbackActive(uint32_t nowMs) const;
  bool wifiFeedbackBadProfile() const;
  bool wifiFeedbackConfigured() const;
  bool wifiFeedbackDrawn() const;
  void markWifiFeedbackDrawn();
  void resetWifiFeedbackDrawn();

 private:
  void requestSelectedFunction(const netlink::RoleInfo& role);

  uint8_t functionIndex_ = 0;
  bool selectionActive_ = false;
  uint8_t shortClickCount_ = 0;
  int64_t firstShortClickUs_ = 0;
  int64_t confirmationPressUs_ = 0;
  uint32_t wifiFeedbackUntilMs_ = 0;
  bool wifiFeedbackBadProfile_ = false;
  bool wifiFeedbackConfigured_ = false;
  bool wifiFeedbackDrawn_ = false;
};

}  // namespace manual_setup
