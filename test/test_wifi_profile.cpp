#include "../src/wifi_profile.h"

static_assert(!wifi_profile::wantBadWifi(false, true, true, false, false, true, false),
              "missing Bad profile always uses Koffer");
static_assert(wifi_profile::wantBadWifi(true, true, true, false, false, true, false),
              "manual Bad choice remains usable before the role is fetched");
static_assert(!wifi_profile::wantBadWifi(true, true, false, true, true, false, false),
              "manual Koffer choice overrides the Info role");
static_assert(wifi_profile::wantBadWifi(true, false, false, true, true, false, false) == false,
              "Info role defaults to Koffer");
static_assert(wifi_profile::wantBadWifi(true, true, false, true, false, false, false),
              "a non-Info role keeps its automatic Bad profile");
static_assert(wifi_profile::wantBadWifi(true, true, false, true, false, true, true),
              "a pending role keeps its automatic Bad profile");
