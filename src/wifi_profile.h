#pragma once

namespace wifi_profile {

constexpr bool wantBadWifi(bool badProfileConfigured, bool manualOverride,
                           bool manualBad, bool roleValid, bool infoRole,
                           bool noRole, bool pendingRole) {
  if (!badProfileConfigured) return false;
  if (manualOverride && (!roleValid || infoRole || (noRole && !pendingRole))) return manualBad;
  return roleValid && ((!infoRole && !noRole) || pendingRole);
}

}  // namespace wifi_profile
