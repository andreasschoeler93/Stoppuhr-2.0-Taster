#pragma once

#include <stdint.h>

namespace info_button {

constexpr uint32_t ACKNOWLEDGE_MS = 2000;
constexpr uint32_t WIFI_SWITCH_MS = 10000;

enum class ReleaseAction : uint8_t { NEXT_PAGE, ACKNOWLEDGE, WIFI_SWITCH };

constexpr ReleaseAction actionForRelease(uint32_t heldMs) {
  if (heldMs >= WIFI_SWITCH_MS) return ReleaseAction::WIFI_SWITCH;
  if (heldMs >= ACKNOWLEDGE_MS) return ReleaseAction::ACKNOWLEDGE;
  return ReleaseAction::NEXT_PAGE;
}

}  // namespace info_button
