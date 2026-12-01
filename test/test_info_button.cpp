#include "../src/info_button.h"

static_assert(info_button::actionForRelease(1999) == info_button::ReleaseAction::NEXT_PAGE,
              "short press changes the Info page");
static_assert(info_button::actionForRelease(2000) == info_button::ReleaseAction::ACKNOWLEDGE,
              "two-second hold acknowledges on release");
static_assert(info_button::actionForRelease(9999) == info_button::ReleaseAction::ACKNOWLEDGE,
              "holds shorter than ten seconds do not change Wi-Fi");
static_assert(info_button::actionForRelease(10000) == info_button::ReleaseAction::WIFI_SWITCH,
              "ten-second hold switches Wi-Fi");
