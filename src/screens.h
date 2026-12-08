#pragma once

#include "measurements.h"
#include "netlink.h"
#include "press_feedback.h"

// Ansichten zeichnen das Vollbild; die Info-Uhr aktualisiert nur ihr Zeitfeld.
namespace screens {

void drawSplash(char letter, const measure::Data& m);
// Fortschrittsanzeige waehrend eines Firmware-Updates (0..100)
void drawUpdate(uint8_t percent);
void drawAbortNotice(netlink::AbortStatus status, bool red);
void drawShutdownNotice(uint8_t secondsRemaining, bool blocked, bool red);
void drawTriggerWarning(bool overflow, size_t queued);
// Gibt die Hintergrundfarbe zurueck (fuer spaetere Updates der unteren Leiste).
uint16_t drawAssign(char letter, const measure::Data& m, uint8_t pendingLane = 0,
                    const char* selection = "Start");
void drawFunctionSelection(char letter, const measure::Data& m, const char* function,
                           uint32_t heldMs, const char* status);
void drawWifiSwitch(char letter, const measure::Data& m, bool badProfile, bool configured);
void drawReleaseNotice();
void drawPressFeedback(PressFeedback::Kind kind, bool offline);

// Rollenansicht "Start" bzw. "Bahn N" mit Zeit, Name, Disziplin und letzter Zeit.
void drawRole(const netlink::RoleInfo& ri, char letter, const measure::Data& m);
void drawRoleBottomBar(const netlink::RoleInfo& ri, char letter, const measure::Data& m);
void drawInfo(const netlink::RoleInfo& ri, char letter, const measure::Data& m,
              uint8_t page, uint8_t alertIndex, bool piOnline,
              netlink::InfoAckResult ack);
void drawInfoBottomBar(const netlink::RoleInfo& ri, char letter,
                       const measure::Data& m, uint8_t alertIndex);
void drawInfoClock(const netlink::RoleInfo& ri);
// Funktest-Ansicht (Rolle RANGE): Signalstaerke in dBm mit Ampelfarbe
void drawRange(const netlink::RoleInfo& ri, char letter, const measure::Data& m);
// Aktualisiert nur das Zeitfeld (laufende Uhr), ohne das ganze Bild zu uebertragen.
void drawRoleClock(const netlink::RoleInfo& ri);

}  // namespace screens
