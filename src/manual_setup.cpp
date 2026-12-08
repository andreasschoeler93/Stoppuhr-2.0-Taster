#include "manual_setup.h"

#include <esp_timer.h>

#include "beep.h"
#include "config.h"
#include "device_log.h"

namespace manual_setup {
namespace {

uint8_t functionCount(const netlink::RoleInfo& role) {
  const uint8_t lanes = role.assignableMaxLane > netlink::RoleInfo::MAX_LANES
      ? netlink::RoleInfo::MAX_LANES : role.assignableMaxLane;
  return static_cast<uint8_t>(2 + lanes + (role.allowInfo ? 1 : 0));
}

void functionAt(const netlink::RoleInfo& role, uint8_t index, char* function,
                size_t functionSize, char* label, size_t labelSize) {
  if (index == 0) {
    strlcpy(function, "starter", functionSize);
    strlcpy(label, "Start", labelSize);
  } else if (index == 1) {
    strlcpy(function, "ziel", functionSize);
    strlcpy(label, "Ziel", labelSize);
  } else {
    const uint8_t laneIndex = static_cast<uint8_t>(index - 2);
    const uint8_t lanes = role.assignableMaxLane > netlink::RoleInfo::MAX_LANES
        ? netlink::RoleInfo::MAX_LANES : role.assignableMaxLane;
    if (laneIndex < lanes) {
      snprintf(function, functionSize, "%u", laneIndex + 1);
      snprintf(label, labelSize, "Bahn %u", laneIndex + 1);
    } else {
      strlcpy(function, "info", functionSize);
      strlcpy(label, "Info", labelSize);
    }
  }
}

}  // namespace

void Controller::requestSelectedFunction(const netlink::RoleInfo& role) {
  shortClickCount_ = 0;
  const uint8_t count = functionCount(role);
  if (count) functionIndex_ %= count;
  char function[12];
  char label[24];
  functionAt(role, functionIndex_, function, sizeof(function), label, sizeof(label));
  selectionActive_ = true;
  if (netlink::requestManualAssignment(function)) {
    device_log::addf("manual function preselection requested: %s", function);
  } else {
    device_log::addf("manual function preselection already pending");
  }
  beep::click();
}

void Controller::handleHold(int64_t pressUs, int64_t nowUs,
                            const netlink::RoleInfo& role) {
  if (pressUs <= 0 || nowUs - pressUs <
                          static_cast<int64_t>(cfg::Timing::FUNCTION_CONFIRM_MS) * 1000 ||
      confirmationPressUs_ == pressUs) {
    return;
  }
  confirmationPressUs_ = pressUs;
  requestSelectedFunction(role);
}

void Controller::handleRelease(int64_t pressUs, int64_t releaseUs,
                               const netlink::RoleInfo& role) {
  if (releaseUs <= pressUs) return;
  const int64_t heldMs = (releaseUs - pressUs) / 1000;
  if (heldMs >= cfg::Timing::FUNCTION_CONFIRM_MS) {
    if (confirmationPressUs_ != pressUs) {
      requestSelectedFunction(role);
    }
    confirmationPressUs_ = 0;
    return;
  }
  if (heldMs >= cfg::Timing::FUNCTION_SHORT_PRESS_MAX_MS) {
    shortClickCount_ = 0;
    return;
  }

  const int64_t windowUs = static_cast<int64_t>(cfg::Timing::WIFI_TRIPLE_CLICK_WINDOW_MS) * 1000;
  if (!shortClickCount_ || releaseUs - firstShortClickUs_ > windowUs) {
    shortClickCount_ = 1;
    firstShortClickUs_ = releaseUs;
  } else {
    shortClickCount_++;
  }

  const uint8_t count = functionCount(role);
  if (count) functionIndex_ = (functionIndex_ + 1) % count;
  selectionActive_ = true;

  if (shortClickCount_ == 3) {
    wifiFeedbackConfigured_ = netlink::toggleWifiProfile(wifiFeedbackBadProfile_);
    wifiFeedbackUntilMs_ = millis() + 2000;
    shortClickCount_ = 0;
    selectionActive_ = false;
    wifiFeedbackDrawn_ = false;
    device_log::addf("manual WiFi profile switch %s",
                     wifiFeedbackConfigured_ ? (wifiFeedbackBadProfile_ ? "Bad" : "Koffer") : "unavailable");
  }
  beep::click();
}

void Controller::expireClicks(int64_t nowUs) {
  if (shortClickCount_ &&
      nowUs - firstShortClickUs_ >
          static_cast<int64_t>(cfg::Timing::WIFI_TRIPLE_CLICK_WINDOW_MS) * 1000) {
    shortClickCount_ = 0;
  }
}

void Controller::leaveUnassignedMode() {
  selectionActive_ = false;
  shortClickCount_ = 0;
}

bool Controller::selectionActive() const {
  return selectionActive_;
}

void Controller::selectedFunction(const netlink::RoleInfo& role, char* function,
                                  size_t functionSize, char* label, size_t labelSize) const {
  functionAt(role, functionIndex_, function, functionSize, label, labelSize);
}

bool Controller::wifiFeedbackActive(uint32_t nowMs) const {
  return wifiFeedbackUntilMs_ && static_cast<int32_t>(wifiFeedbackUntilMs_ - nowMs) > 0;
}

bool Controller::wifiFeedbackBadProfile() const {
  return wifiFeedbackBadProfile_;
}

bool Controller::wifiFeedbackConfigured() const {
  return wifiFeedbackConfigured_;
}

bool Controller::wifiFeedbackDrawn() const {
  return wifiFeedbackDrawn_;
}

void Controller::markWifiFeedbackDrawn() {
  wifiFeedbackDrawn_ = true;
}

void Controller::resetWifiFeedbackDrawn() {
  wifiFeedbackDrawn_ = false;
}

}  // namespace manual_setup
