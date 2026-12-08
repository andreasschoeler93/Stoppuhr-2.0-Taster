#pragma once

#include <stdint.h>

// Zero means no contact; at rollover, represent zero as one millisecond earlier.
constexpr uint32_t contactTimestamp(uint32_t now) {
  return now == 0 ? UINT32_MAX : now;
}

constexpr bool contactIsRecent(uint32_t timestamp, uint32_t now, uint32_t timeout) {
  return timestamp != 0 && static_cast<uint32_t>(now - timestamp) < timeout;
}
