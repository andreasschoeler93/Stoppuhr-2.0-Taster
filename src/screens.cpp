#include "screens.h"

#include <Fonts/FreeSans9pt7b.h>
#include <Fonts/FreeSans12pt7b.h>
#include <Fonts/FreeSans24pt7b.h>

#include "config.h"
#include "display.h"
#include "netlink.h"

namespace screens {
namespace {

uint16_t bgFromPercent(uint8_t percent) {
  if (percent >= 60) return cfg::rgb565(0, 160, 0);
  if (percent >= 25) return cfg::rgb565(200, 140, 0);
  return cfg::rgb565(180, 0, 0);
}

uint16_t infoBackground(const netlink::RoleInfo& ri, uint8_t alertIndex) {
  if (!ri.infoAlertCount) return cfg::rgb565(15, 35, 70);
  const uint8_t index = alertIndex % ri.infoAlertCount;
  return ri.infoAlertLevels[index] == 2
      ? cfg::rgb565(95, 15, 20)
      : cfg::rgb565(85, 60, 10);
}

void printCentered(const char* text, int baselineY) {
  GFXcanvas16& c = display::canvas();
  int16_t xb, yb;
  uint16_t w, h;
  c.getTextBounds(text, 0, 0, &xb, &yb, &w, &h);
  c.setCursor((cfg::Screen::W - (int)w) / 2, baselineY);
  c.print(text);
}

void printCenteredAt(const char* text, int centerX, int baselineY) {
  GFXcanvas16& c = display::canvas();
  int16_t xb, yb;
  uint16_t w, h;
  c.getTextBounds(text, 0, 0, &xb, &yb, &w, &h);
  c.setCursor(centerX - (int)w / 2, baselineY);
  c.print(text);
}

uint16_t roleBg(const netlink::RoleInfo& ri) {
  if (ri.role == netlink::RoleInfo::STARTER) return cfg::Colors::ROLE_START;
  if (ri.role == netlink::RoleInfo::FINISH) return cfg::Colors::ROLE_FINISH;
  switch (ri.state) {
    case netlink::RoleInfo::RUNNING: return cfg::Colors::ROLE_RUNNING;
    case netlink::RoleInfo::STOPPED:
    case netlink::RoleInfo::INACTIVE: return cfg::Colors::ROLE_STOPPED;
    default: return cfg::Colors::ROLE_READY;
  }
}

void formatTime(char* out, size_t size, int32_t ms) {
  if (ms < 0) {
    snprintf(out, size, "--:--,--");
    return;
  }
  int32_t cs = ms / 10;
  snprintf(out, size, "%02ld:%02ld,%02ld", (long)(cs / 6000), (long)((cs / 100) % 60), (long)(cs % 100));
}

void drawInfoTime(const netlink::RoleInfo& ri) {
  const int32_t timeMs = ri.state == netlink::RoleInfo::RUNNING
      ? ri.elapsedMs + (int32_t)(millis() - ri.recvMs)
      : ri.state == netlink::RoleInfo::STOPPED ? ri.timeMs : -1;
  char time[16];
  formatTime(time, sizeof(time), timeMs);
  GFXcanvas16& c = display::canvas();
  c.setFont(&FreeSans24pt7b);
  c.setTextColor(ri.state == netlink::RoleInfo::STOPPED
                     ? cfg::Colors::TIME_STOPPED : cfg::Colors::WHITE);
  printCentered(time, 142);
}

// Aktuell anzuzeigende Zeit; -1 = unbekannt
int32_t shownTime(const netlink::RoleInfo& ri) {
  if (ri.state == netlink::RoleInfo::RUNNING) return ri.elapsedMs + (int32_t)(millis() - ri.recvMs);
  if (ri.state == netlink::RoleInfo::STOPPED) return ri.timeMs;
  return -1;
}

// Kuerzt Text mit "..." so, dass er in die Bildschirmbreite passt.
void printFitted(const char* text, int baselineY, uint16_t color) {
  GFXcanvas16& c = display::canvas();
  char buf[40];
  uint8_t umlauts[sizeof(buf)] = {};
  size_t i = 0;
  while (*text && i < sizeof(buf) - 1) {
    char ch = *text++;
    switch ((uint8_t)ch) {
      case 0x01: ch = 'a'; umlauts[i] = 1; break;
      case 0x02: ch = 'o'; umlauts[i] = 2; break;
      case 0x03: ch = 'u'; umlauts[i] = 3; break;
      case 0x04: ch = 'A'; umlauts[i] = 4; break;
      case 0x05: ch = 'O'; umlauts[i] = 5; break;
      case 0x06: ch = 'U'; umlauts[i] = 6; break;
    }
    buf[i++] = ch;
  }
  buf[i] = '\0';
  const int maxW = cfg::Screen::W - 2 * cfg::Screen::SAFE;
  for (;;) {
    int16_t xb, yb;
    uint16_t w, h;
    c.getTextBounds(buf, 0, 0, &xb, &yb, &w, &h);
    size_t n = strlen(buf);
    if ((int)w <= maxW || n <= 4) break;
    buf[n - 4] = '.';
    buf[n - 3] = '.';
    buf[n - 2] = '.';
    buf[n - 1] = '\0';
  }

  int16_t xb, yb;
  uint16_t w, h;
  c.getTextBounds(buf, 0, 0, &xb, &yb, &w, &h);
  int16_t cursorX = (cfg::Screen::W - (int)w) / 2;
  c.setCursor(cursorX, baselineY);
  for (size_t j = 0; buf[j]; ++j) {
    if (umlauts[j]) {
      char glyph[2] = {buf[j], '\0'};
      int16_t gx, gy;
      uint16_t gw, gh;
      c.getTextBounds(glyph, cursorX, baselineY, &gx, &gy, &gw, &gh);
      int16_t dotX = gx + (int16_t)gw / 2;
      int16_t dotY = gy - 2;
      c.fillCircle(dotX - 2, dotY, 1, color);
      c.fillCircle(dotX + 2, dotY, 1, color);
    }
    c.write((uint8_t)buf[j]);
    cursorX = c.getCursorX();
  }
}

void printAlertLines(const char* text, int baselineY, uint16_t color) {
  const char* cursor = text;
  for (uint8_t row = 0; row < 3 && *cursor; ++row) {
    char line[32];
    size_t length = 0;
    size_t lastSpace = SIZE_MAX;
    while (cursor[length] && length < sizeof(line) - 1) {
      if (cursor[length] == ' ') lastSpace = length;
      if (cursor[length] == '\n') break;
      ++length;
    }
    if (cursor[length] && lastSpace != SIZE_MAX) length = lastSpace;
    if (length == 0 && cursor[0]) length = min(strlen(cursor), sizeof(line) - 1);
    memcpy(line, cursor, length);
    line[length] = '\0';
    printFitted(line, baselineY + row * 22, color);
    cursor += length;
    while (*cursor == ' ' || *cursor == '\n') ++cursor;
  }
}

void drawInfoLanes(const netlink::RoleInfo& ri) {
  GFXcanvas16& c = display::canvas();
  c.setFont(&FreeSans9pt7b);
  c.setTextColor(cfg::Colors::GREY);
  if (!ri.laneCount) {
    printCentered("Keine Bahnen", 218);
    return;
  }
  printCentered("Gruen: laeuft  Gelb: fertig", 182);
  printCentered("Blau: bereit  Grau: frei", 198);

  const uint8_t count = min(ri.laneCount, netlink::RoleInfo::MAX_LANES);
  const int gap = 3;
  const int maxWidth = cfg::Screen::W - 2 * cfg::Screen::SAFE;
  const int chipWidth = (maxWidth - gap * (count - 1)) / count;
  const int chipHeight = 24;
  const int y = 204;
  const int totalWidth = chipWidth * count + gap * (count - 1);
  const int startX = (cfg::Screen::W - totalWidth) / 2;
  for (uint8_t i = 0; i < count; ++i) {
    const netlink::RoleInfo::Lane& lane = ri.lanes[i];
    const uint16_t color = lane.state == netlink::RoleInfo::RUNNING
        ? cfg::rgb565(0, 150, 45)
        : lane.state == netlink::RoleInfo::STOPPED
            ? cfg::rgb565(170, 120, 0)
            : lane.state == netlink::RoleInfo::READY
                ? cfg::rgb565(45, 90, 135)
                : cfg::rgb565(55, 65, 80);
    const int x = startX + i * (chipWidth + gap);
    c.fillRoundRect(x, y, chipWidth, chipHeight, 3, color);
    char number[4];
    snprintf(number, sizeof(number), "%u", lane.number);
    c.setTextColor(cfg::Colors::WHITE);
    printCenteredAt(number, x + chipWidth / 2, y + 18);
  }
}

void drawInfoPiVitals(const netlink::RoleInfo& ri) {
  GFXcanvas16& c = display::canvas();
  uint8_t count = ri.infoPiCount;
  if (count > netlink::RoleInfo::INFO_PI_MAX) count = netlink::RoleInfo::INFO_PI_MAX;
  if (!count) {
    c.setFont(&FreeSans12pt7b);
    c.setTextColor(cfg::Colors::GREY);
    printCentered("Keine Pi-Daten", 145);
    return;
  }

  const int gap = 8;
  const int cardWidth = count == 1
      ? cfg::Screen::W - 2 * cfg::Screen::SAFE
      : (cfg::Screen::W - 2 * cfg::Screen::SAFE - gap) / 2;
  const int totalWidth = cardWidth * count + gap * (count - 1);
  const int startX = (cfg::Screen::W - totalWidth) / 2;
  const int cardY = 80;
  const int cardHeight = 145;
  for (uint8_t i = 0; i < count; ++i) {
    const int x = startX + i * (cardWidth + gap);
    const int centerX = x + cardWidth / 2;
    c.drawRoundRect(x, cardY, cardWidth, cardHeight, 5, cfg::rgb565(80, 105, 140));
    c.setFont(&FreeSans9pt7b);
    c.setTextColor(cfg::Colors::WHITE);
    printCenteredAt(ri.infoPiNames[i][0] ? ri.infoPiNames[i] : "Pi",
                    centerX, 102);

    char status[20];
    uint16_t statusColor = cfg::Colors::GREY;
    if (ri.infoPiOnline[i]) {
      snprintf(status, sizeof(status), "Aktuell");
      statusColor = cfg::rgb565(100, 255, 130);
    } else if (ri.infoPiAgeS[i] != 0xFFFF && ri.infoPiAgeS[i] < 60) {
      snprintf(status, sizeof(status), "Alt %us", ri.infoPiAgeS[i]);
    } else if (ri.infoPiAgeS[i] != 0xFFFF) {
      snprintf(status, sizeof(status), "Alt %um", ri.infoPiAgeS[i] / 60);
    } else {
      snprintf(status, sizeof(status), "Keine Daten");
    }
    c.setTextColor(statusColor);
    printCenteredAt(status, centerX, 123);
    c.drawFastHLine(x + 7, 133, cardWidth - 14, cfg::rgb565(80, 105, 140));

    char value[24];
    if (ri.infoPiCpuTempX10[i] >= 0) {
      snprintf(value, sizeof(value), "Temp: %.1f C",
               ri.infoPiCpuTempX10[i] / 10.0f);
    } else {
      snprintf(value, sizeof(value), "Temp: --.- C");
    }
    c.setTextColor(cfg::Colors::WHITE);
    printCenteredAt(value, centerX, 157);

    if (ri.infoPiCpuPercent[i] >= 0) {
      snprintf(value, sizeof(value), "CPU: %d%%", ri.infoPiCpuPercent[i]);
    } else {
      snprintf(value, sizeof(value), "CPU: --%%");
    }
    printCenteredAt(value, centerX, 184);

    if (ri.infoPiMemPercent[i] >= 0) {
      snprintf(value, sizeof(value), "RAM: %d%%", ri.infoPiMemPercent[i]);
    } else {
      snprintf(value, sizeof(value), "RAM: --%%");
    }
    printCenteredAt(value, centerX, 211);
  }
}

void drawTime(const netlink::RoleInfo& ri, uint16_t bg) {
  GFXcanvas16& c = display::canvas();
  c.fillRect(0, cfg::Layout::ROLE_TIME_BAND_TOP, cfg::Screen::W, cfg::Layout::ROLE_TIME_BAND_H, bg);
  char t[16];
  formatTime(t, sizeof(t), shownTime(ri));
  c.setTextColor(ri.state == netlink::RoleInfo::STOPPED ? cfg::Colors::TIME_STOPPED : cfg::Colors::WHITE);
  c.setFont(&FreeSans24pt7b);
  int16_t xb, yb;
  uint16_t w, h;
  c.getTextBounds(t, 0, 0, &xb, &yb, &w, &h);
  if ((int)w > cfg::Screen::W - 2 * cfg::Screen::SAFE) c.setFont(&FreeSans12pt7b);
  printCentered(t, cfg::Layout::ROLE_TIME_BASELINE_Y);
}

// Starter: alle Bahnen untereinander, links Ziffer, rechts Zeit.
void drawLaneList(const netlink::RoleInfo& ri, uint16_t bg) {
  GFXcanvas16& c = display::canvas();
  const int top = ri.offline ? 82 : cfg::Layout::STARTER_LIST_TOP;
  const int h = cfg::Layout::STARTER_LIST_BOTTOM - top;
  c.fillRect(0, top, cfg::Screen::W, h, bg);
  if (ri.laneCount == 0) {
    c.setFont(&FreeSans9pt7b);
    c.setTextColor(cfg::Colors::SUB);
    printCentered("keine Bahnen", top + h / 2);
    return;
  }
  const int rowH = min(34, h / ri.laneCount);
  const bool big = rowH >= 24;
  c.setFont(big ? &FreeSans12pt7b : &FreeSans9pt7b);
  const int shift = big ? 7 : 5;
  const int32_t running = ri.state == netlink::RoleInfo::RUNNING ? shownTime(ri) : -1;
  for (uint8_t i = 0; i < ri.laneCount; i++) {
    const netlink::RoleInfo::Lane& l = ri.lanes[i];
    const int base = top + i * rowH + rowH / 2 + shift;
    int32_t ms = l.state == netlink::RoleInfo::STOPPED ? l.ms
               : l.state == netlink::RoleInfo::RUNNING ? running
                                                        : -1;
    char num[4];
    snprintf(num, sizeof(num), "%u", l.number);
    char t[16];
    formatTime(t, sizeof(t), ms);
    c.setTextColor(cfg::Colors::WHITE);
    c.setCursor(cfg::Screen::SAFE, base);
    c.print(num);
    c.setTextColor(ms < 0 ? cfg::Colors::SUB
                          : l.state == netlink::RoleInfo::STOPPED ? cfg::Colors::TIME_STOPPED
                                                                  : cfg::Colors::WHITE);
    int16_t xb, yb;
    uint16_t w, hh;
    c.getTextBounds(t, 0, 0, &xb, &yb, &w, &hh);
    c.setCursor(cfg::Screen::W - cfg::Screen::SAFE - (int)w, base);
    c.print(t);
  }
}

uint16_t offlineBg(const netlink::RoleInfo& ri) {
  switch (ri.state) {
    case netlink::RoleInfo::RUNNING: return cfg::Colors::ROLE_RUNNING;
    case netlink::RoleInfo::STOPPED: return cfg::Colors::ROLE_STOPPED;
    default: return cfg::Colors::ROLE_READY;
  }
}

void drawOfflineMessage(int firstBaseline) {
  GFXcanvas16& c = display::canvas();
  c.setFont(&FreeSans9pt7b);
  c.setTextColor(cfg::Colors::SUB);
  const char* status = !netlink::wifiConnected() ? "WLAN-Verbindung getrennt"
                      : netlink::piReachable() ? "Pi antwortet, Statusfehler"
                                               : "Pi nicht erreichbar";
  printCentered(status, firstBaseline);
  printCentered("Zeiten folgen spaeter", firstBaseline + 20);
}

// Pi nicht erreichbar: schlichte Stoppuhr (Rolle links, "Offline" rechts), die Zeiten werden spaeter nachgetragen.
void drawOfflineRole(const netlink::RoleInfo& ri, char letter, const measure::Data& m) {
  GFXcanvas16& c = display::canvas();
  const uint16_t bg = offlineBg(ri);
  c.fillScreen(bg);
  c.setTextColor(cfg::Colors::WHITE);
  char head[12];
  if (ri.role == netlink::RoleInfo::STARTER) snprintf(head, sizeof(head), "Start");
  else if (ri.role == netlink::RoleInfo::FINISH) snprintf(head, sizeof(head), "Ziel");
  else snprintf(head, sizeof(head), "Bahn %u", ri.lane);
  c.setFont(&FreeSans12pt7b);
  c.setCursor(cfg::Screen::SAFE, cfg::Layout::ROLE_HEADER_Y);
  c.print(head);
  int16_t xb, yb;
  uint16_t w, h;
  const char* status = ri.demoMode ? "DEMO/offline" : "Offline";
  c.setFont(ri.demoMode ? &FreeSans9pt7b : &FreeSans12pt7b);
  c.getTextBounds(status, 0, 0, &xb, &yb, &w, &h);
  c.setCursor(cfg::Screen::W - cfg::Screen::SAFE - (int)w, cfg::Layout::ROLE_HEADER_Y);
  c.print(status);

  if (ri.role == netlink::RoleInfo::FINISH || (ri.role == netlink::RoleInfo::STARTER && ri.combo)) {
    drawOfflineMessage(54);
    drawLaneList(ri, bg);
    display::renderBottomBar(bg, letter, m);
    return;
  } else if (ri.role == netlink::RoleInfo::STARTER) {
    // Start bestaetigen: Lauf und Zustand gross, damit klar ist, dass der Druck zaehlt
    drawTime(ri, bg);
    char s[32];
    if (ri.state == netlink::RoleInfo::RUNNING) snprintf(s, sizeof(s), "Start Lauf %u", ri.run);
    else if (ri.state == netlink::RoleInfo::STOPPED) snprintf(s, sizeof(s), "Lauf %u beendet", ri.run);
    else snprintf(s, sizeof(s), "Bereit: Lauf %u", ri.run);
    c.setFont(&FreeSans12pt7b);
    c.setTextColor(cfg::Colors::WHITE);
    printCentered(s, cfg::Layout::ROLE_NAME_Y);
    drawOfflineMessage(cfg::Layout::ROLE_DISCIPLINE_Y + 4);
    display::renderBottomBar(bg, letter, m);
    return;
  } else {
    drawTime(ri, bg);
  }
  drawOfflineMessage(cfg::Layout::ROLE_NAME_Y);
  display::renderBottomBar(bg, letter, m);
}

}  // namespace

// Funktest: Signalstaerke gross, Hintergrund gruen/gelb/rot
void drawRange(const netlink::RoleInfo& ri, char letter, const measure::Data& m) {
  GFXcanvas16& c = display::canvas();
  const int rssi = netlink::wifiRssi();
  const bool online = netlink::wifiLevel() > 0;
  uint16_t bg = cfg::rgb565(0, 140, 0);
  const char* verdict = "gut";
  if (!online || rssi <= ri.rangeCrit) {
    bg = cfg::rgb565(180, 0, 0);
    verdict = online ? "kritisch" : "kein WLAN";
  } else if (rssi <= ri.rangeWarn) {
    bg = cfg::rgb565(200, 140, 0);
    verdict = "schwach";
  }
  c.fillScreen(bg);
  c.setTextColor(cfg::Colors::WHITE);
  c.setFont(&FreeSans12pt7b);
  c.setCursor(cfg::Screen::SAFE, cfg::Layout::ROLE_HEADER_Y);
  c.print("Funktest");
  if (ri.demoMode) {
    c.setFont(&FreeSans9pt7b);
    c.setTextColor(cfg::rgb565(255, 190, 60));
    printCentered("DEMOMODUS", 242);
  }

  char text[16];
  if (online) snprintf(text, sizeof(text), "%d", rssi);
  else snprintf(text, sizeof(text), "--");
  c.setFont(&FreeSans24pt7b);
  printCentered(text, 130);
  c.setFont(&FreeSans12pt7b);
  printCentered("dBm", 160);
  printCentered(verdict, 195);

  // Balken: -100 dBm (leer) bis -40 dBm (voll)
  const int x = cfg::Screen::SAFE + 4;
  const int w = cfg::Screen::W - 2 * x;
  const int fill = online ? constrain((rssi + 100) * w / 60, 0, w) : 0;
  c.drawRect(x, 210, w, 10, cfg::Colors::WHITE);
  c.fillRect(x, 210, fill, 10, cfg::Colors::WHITE);

  display::renderBottomBar(bg, letter, m);
}

void drawAbortNotice(netlink::AbortStatus status, bool red) {
  if (!display::ready()) return;
  GFXcanvas16& c = display::canvas();
  c.fillScreen(red ? cfg::rgb565(180, 0, 0) : cfg::rgb565(0, 130, 0));
  c.setTextColor(cfg::Colors::WHITE);
  c.setFont(&FreeSans12pt7b);
  printCentered("Achtung", 90);
  printCentered("Startabbruch", 125);
  c.setFont(&FreeSans9pt7b);
  const char* text = status == netlink::AbortStatus::NONE ? "5 Sekunden halten"
                   : status == netlink::AbortStatus::PENDING ? "Warte auf Pi"
                   : status == netlink::AbortStatus::CONFIRMED ? "Pi hat bestaetigt"
                   : "Fehler: Pi / Lauf pruefen";
  printCentered(text, 175);
  display::flush();
}

void drawShutdownNotice(uint8_t secondsRemaining, bool blocked, bool red) {
  if (!display::ready()) return;
  GFXcanvas16& c = display::canvas();
  c.fillScreen(blocked ? cfg::rgb565(180, 0, 0)
                       : red ? cfg::rgb565(180, 0, 0) : cfg::rgb565(35, 0, 0));
  c.setTextColor(cfg::Colors::WHITE);
  c.setFont(&FreeSans12pt7b);
  printCentered(blocked ? "AUS GESPERRT" : "Achtung", 85);
  if (blocked) {
    printCentered("Lauf aktiv", 135);
    c.setFont(&FreeSans9pt7b);
    printCentered("Loslassen", 180);
  } else {
    printCentered("Ausschalten", 130);
    c.setFont(&FreeSans9pt7b);
    char countdown[24];
    snprintf(countdown, sizeof(countdown), "in %u Sekunden", secondsRemaining);
    printCentered(countdown, 170);
    printCentered("Loslassen = Abbruch", 205);
  }
  display::flush();
}

void drawTriggerWarning(bool overflow, size_t queued) {
  if (!display::ready()) return;
  GFXcanvas16& c = display::canvas();
  c.fillScreen(cfg::rgb565(180, 0, 0));
  c.setTextColor(cfg::Colors::WHITE);
  c.setFont(&FreeSans12pt7b);
  printCentered("ACHTUNG", 80);
  printCentered(overflow ? "Druck verloren" : "Druck abgelehnt", 120);
  c.setFont(&FreeSans9pt7b);
  printCentered(overflow ? "Puffer voll" : "Pi / Zuordnung pruefen", 160);
  printCentered("Zeiten manuell pruefen!", 190);
  char pending[32];
  snprintf(pending, sizeof(pending), "%u noch im Puffer", static_cast<unsigned>(queued));
  printCentered(pending, 225);
  display::flush();
}

void drawPressFeedback(PressFeedback::Kind kind, bool offline) {
  if (!display::ready()) return;
  GFXcanvas16& c = display::canvas();
  c.fillScreen(cfg::rgb565(255, 220, 0));
  const uint16_t ink = cfg::rgb565(20, 20, 20);
  c.drawRoundRect(15, 25, 210, 230, 15, ink);
  c.drawRoundRect(18, 28, 204, 224, 13, ink);
  c.fillRoundRect(65, 40, 110, 28, 8, ink);
  c.setTextColor(cfg::Colors::WHITE);
  c.setFont(&FreeSans9pt7b);
  printCentered("TASTER", 60);
  c.setTextColor(ink);
  c.setFont(&FreeSans24pt7b);
  const bool start = kind == PressFeedback::Kind::START ||
      kind == PressFeedback::Kind::START_PENDING || kind == PressFeedback::Kind::START_WAITING ||
      kind == PressFeedback::Kind::START_PHASE;
  const bool stop = kind == PressFeedback::Kind::STOP || kind == PressFeedback::Kind::STOP_PENDING;
  printCentered(start ? "START!" : stop ? "STOPP!" : "Signal!", 130);
  c.drawFastHLine(46, 147, 148, ink);
  c.setFont(&FreeSans9pt7b);
  if (kind == PressFeedback::Kind::START_WAITING) {
    printCentered("Lauf noch nicht", 176);
    printCentered("gestartet", 198);
  } else if (kind == PressFeedback::Kind::START_PHASE) {
    printCentered("Startphase", 176);
    printCentered("Kein Stopp", 198);
  } else {
    printCentered("Taster betaetigt", 176);
    if (kind == PressFeedback::Kind::START_PENDING || kind == PressFeedback::Kind::STOP_PENDING)
      printCentered("Wertung offen", 198);
  }
  if (offline) printCentered("Offline - Zeiten folgen", 230);
  display::flush();
}

void drawSplash(char letter, const measure::Data& m) {
  if (!display::ready()) return;

  GFXcanvas16& c = display::canvas();
  c.fillScreen(cfg::Colors::SPLASH);

  c.setTextColor(cfg::Colors::WHITE);
  c.setFont(&FreeSans12pt7b);
  printCentered("Stoppuhr 2.0", 120);

  c.setTextColor(cfg::Colors::SUB);
  c.setFont(&FreeSans9pt7b);
  printCentered(FW_VERSION, 160);

  display::renderBottomBar(cfg::Colors::SPLASH, letter, m);
}

void drawUpdate(uint8_t percent) {
  if (!display::ready()) return;
  GFXcanvas16& c = display::canvas();
  c.fillScreen(cfg::Colors::SPLASH);
  c.setTextColor(cfg::Colors::WHITE);
  c.setFont(&FreeSans12pt7b);
  printCentered("Update", 110);
  char t[8];
  snprintf(t, sizeof(t), "%u%%", percent);
  c.setFont(&FreeSans24pt7b);
  printCentered(t, 165);
  const int x = cfg::Screen::SAFE + 4;
  const int w = cfg::Screen::W - 2 * x;
  c.drawRect(x, 190, w, 12, cfg::Colors::WHITE);
  c.fillRect(x + 2, 192, (w - 4) * percent / 100, 8, cfg::Colors::TIME_STOPPED);
  c.setFont(&FreeSans9pt7b);
  c.setTextColor(cfg::Colors::GREY);
  printCentered("nicht ausschalten", 230);
  display::flush();
}

uint16_t drawAssign(char letter, const measure::Data& m, uint8_t pendingLane,
                    const char* selection) {
  if (!display::ready()) return cfg::Colors::PREP_BG;

  GFXcanvas16& c = display::canvas();
  bool batteryKnown = isfinite(m.vbat);
  uint16_t bg = batteryKnown ? bgFromPercent(m.vbatPercent) : cfg::Colors::PREP_BG;
  c.fillScreen(bg);

  c.setTextColor(cfg::Colors::WHITE);
  c.setFont(&FreeSans12pt7b);
  char percent[8];
  if (batteryKnown) snprintf(percent, sizeof(percent), "%u%%", m.vbatPercent);
  else snprintf(percent, sizeof(percent), "--%%");
  const bool lowBattery = batteryKnown && measure::batteryWarningActive();
  const bool batteryVisible = !lowBattery
    || ((millis() / cfg::Timing::LOW_BATTERY_BLINK_MS) % 2 == 0);
  if (batteryVisible) printCentered(percent, cfg::Layout::ASSIGN_PCT_BASELINE_Y);

  c.setFont(&FreeSans24pt7b);
  const char letterText[] = {letter, '\0'};
  printCentered(letterText, cfg::Layout::ASSIGN_LETTER_BASELINE_Y);

  c.setFont(&FreeSans9pt7b);
  if (pendingLane == 0) {
    c.setTextColor(cfg::Colors::WHITE);
    char selected[40];
    snprintf(selected, sizeof(selected), "Auswahl: %s", selection ? selection : "Start");
    printCentered(selected, 175);
    c.setTextColor(cfg::Colors::GREY);
    printCentered("Kurz: Funktion wechseln", 193);
    printCentered("5 s: Auswahl vormerken", 209);
    printCentered("3x kurz: WLAN wechseln", 225);
  }
  if (pendingLane != 0) {
    // Bereitschaft: Tausch wartet auf den ersten Tastendruck vor Ort
    char hint[24];
    if (pendingLane == netlink::RoleInfo::PENDING_STARTER) snprintf(hint, sizeof(hint), "Bereit: Start");
    else if (pendingLane == netlink::RoleInfo::PENDING_FINISH) snprintf(hint, sizeof(hint), "Bereit: Ziel");
    else if (pendingLane == netlink::RoleInfo::PENDING_INFO) snprintf(hint, sizeof(hint), "Bereit: Info");
    else snprintf(hint, sizeof(hint), "Bereit: Bahn %u", pendingLane);
    c.setTextColor(cfg::Colors::WHITE);
    printCentered(hint, 185);
    c.setTextColor(cfg::Colors::GREY);
    printCentered("Kurz = uebernehmen", 207);
  }
#if VBAT_SCREEN_DEBUG
  char dbg[40];
  snprintf(dbg, sizeof(dbg), "Akku %.3f V", m.vbatCalc);
  printCentered(dbg, 192);
  snprintf(dbg, sizeof(dbg), "raw %lu  adc %.3fV", (unsigned long)m.rawAverage, m.adcVoltage);
  printCentered(dbg, 208);
  if (netlink::wifiLevel()) snprintf(dbg, sizeof(dbg), "WLAN %d dBm", netlink::wifiRssi());
  else snprintf(dbg, sizeof(dbg), "WLAN offline");
  printCentered(dbg, 176);
#endif

  display::renderBottomBar(bg, letter, m);
  return bg;
}

void drawFunctionSelection(char letter, const measure::Data& m, const char* function,
                           uint32_t heldMs, const char* status) {
  if (!display::ready()) return;
  GFXcanvas16& c = display::canvas();
  const bool batteryKnown = isfinite(m.vbat);
  const uint16_t bg = batteryKnown ? bgFromPercent(m.vbatPercent) : cfg::Colors::PREP_BG;
  c.fillScreen(bg);
  c.setTextColor(cfg::Colors::WHITE);

  c.setFont(&FreeSans12pt7b);
  char percent[8];
  if (batteryKnown) snprintf(percent, sizeof(percent), "%u%%", m.vbatPercent);
  else snprintf(percent, sizeof(percent), "--%%");
  printCentered(percent, cfg::Layout::ASSIGN_PCT_BASELINE_Y);

  c.setFont(&FreeSans24pt7b);
  const char letterText[] = {letter, '\0'};
  printCentered(letterText, cfg::Layout::ASSIGN_LETTER_BASELINE_Y);

  c.setFont(&FreeSans9pt7b);
  c.setTextColor(cfg::Colors::WHITE);
  printCentered("FUNKTION ZUWEISEN", 170);
  c.setTextColor(cfg::Colors::WHITE);
  printCentered(function, 190);
  c.setFont(&FreeSans9pt7b);
  c.setTextColor(cfg::Colors::GREY);
  printCentered(status, 208);
  const int barX = cfg::Screen::SAFE + 4;
  const int barW = cfg::Screen::W - 2 * barX;
  c.drawRect(barX, 218, barW, 8, cfg::Colors::WHITE);
  const uint32_t progress = heldMs >= cfg::Timing::FUNCTION_CONFIRM_MS
      ? cfg::Timing::FUNCTION_CONFIRM_MS : heldMs;
  c.fillRect(barX + 1, 220,
             (barW - 2) * progress / cfg::Timing::FUNCTION_CONFIRM_MS, 4,
             cfg::Colors::TIME_STOPPED);
  display::renderBottomBar(bg, letter, m);
}

void drawWifiSwitch(char letter, const measure::Data& m, bool badProfile, bool configured) {
  if (!display::ready()) return;
  GFXcanvas16& c = display::canvas();
  const uint16_t bg = cfg::Colors::SPLASH;
  c.fillScreen(bg);
  c.setTextColor(configured ? cfg::Colors::WHITE : cfg::rgb565(255, 120, 100));
  c.setFont(&FreeSans12pt7b);
  printCentered(configured ? "WLAN gewechselt" : "WLAN nicht konfiguriert", 112);
  c.setFont(&FreeSans24pt7b);
  printCentered(configured ? (badProfile ? "Bad" : "Koffer") : "—", 170);
  c.setFont(&FreeSans9pt7b);
  c.setTextColor(cfg::Colors::GREY);
  printCentered("Nur Profilwechsel, keine Zeitnahme", 218);
  display::renderBottomBar(bg, letter, m);
}

void drawReleaseNotice() {
  if (!display::ready()) return;
  GFXcanvas16& c = display::canvas();
  c.fillScreen(cfg::rgb565(90, 8, 8));
  c.setTextColor(cfg::rgb565(255, 220, 80));
  c.setFont(&FreeSans12pt7b);
  printCentered("ACHTUNG", 76);
  c.setTextColor(cfg::Colors::WHITE);
  c.setFont(&FreeSans12pt7b);
  printCentered("WETTKAMPF", 126);
  printCentered("FREIGEGEBEN", 158);
  c.setTextColor(cfg::rgb565(150, 255, 150));
  c.setFont(&FreeSans9pt7b);
  printCentered("ZEITMESSUNG AKTIV", 208);
  display::flush();
}

void drawRole(const netlink::RoleInfo& ri, char letter, const measure::Data& m) {
  if (!display::ready()) return;

  if (ri.offline) {
    drawOfflineRole(ri, letter, m);
    return;
  }

  if (ri.role == netlink::RoleInfo::RANGE) {
    drawRange(ri, letter, m);
    return;
  }

  GFXcanvas16& c = display::canvas();
  const uint16_t bg = roleBg(ri);
  c.fillScreen(bg);
  c.setTextColor(cfg::Colors::WHITE);

  // Kopfzeile: Rolle links, Lauf rechts
  char head[12];
  if (ri.role == netlink::RoleInfo::STARTER) snprintf(head, sizeof(head), "Start");
  else if (ri.role == netlink::RoleInfo::FINISH) snprintf(head, sizeof(head), "Ziel");
  else snprintf(head, sizeof(head), "Bahn %u", ri.lane);
  c.setFont(&FreeSans12pt7b);
  c.setCursor(cfg::Screen::SAFE, cfg::Layout::ROLE_HEADER_Y);
  c.print(head);
  char run[20];
  if (ri.demoMode) snprintf(run, sizeof(run), "Demo %u", ri.demoRound);
  else if (ri.attempt > 1) snprintf(run, sizeof(run), "Lauf %u/%u", ri.run, ri.attempt);
  else snprintf(run, sizeof(run), "Lauf %u", ri.run);
  int16_t xb, yb;
  uint16_t w, h;
  c.getTextBounds(run, 0, 0, &xb, &yb, &w, &h);
  c.setCursor(cfg::Screen::W - cfg::Screen::SAFE - (int)w, cfg::Layout::ROLE_HEADER_Y);
  c.print(run);

  if (ri.role == netlink::RoleInfo::STARTER || ri.role == netlink::RoleInfo::FINISH) {
    drawLaneList(ri, bg);
    display::renderBottomBar(bg, letter, m);
    return;
  }

  drawTime(ri, bg);

  c.setFont(&FreeSans12pt7b);
  printFitted(ri.name, cfg::Layout::ROLE_NAME_Y, cfg::Colors::WHITE);
  c.setFont(&FreeSans9pt7b);
  c.setTextColor(cfg::Colors::SUB);
  printFitted(ri.discipline, cfg::Layout::ROLE_DISCIPLINE_Y, cfg::Colors::SUB);

  c.drawFastHLine(cfg::Screen::SAFE, cfg::Layout::ROLE_SEPARATOR_Y, cfg::Screen::W - 2 * cfg::Screen::SAFE,
                  cfg::Colors::SUB);

  const bool starter = ri.role == netlink::RoleInfo::STARTER;
  c.setFont(&FreeSans9pt7b);
  printCentered(starter ? "Letzter Lauf" : "Letzte Zeit", cfg::Layout::ROLE_LAST_LABEL_Y);
  char last[16];
  formatTime(last, sizeof(last), ri.lastMs);
  c.setTextColor(cfg::Colors::WHITE);
  c.setFont(&FreeSans12pt7b);
  printCentered(last, cfg::Layout::ROLE_LAST_TIME_Y);
  if (ri.lastMs >= 0) {
    char meta[40];
    if (starter || !ri.lastName[0]) {
      if (ri.lastAttempt > 1) snprintf(meta, sizeof(meta), "Lauf %u/%u", ri.lastRun, ri.lastAttempt);
      else snprintf(meta, sizeof(meta), "Lauf %u", ri.lastRun);
    }
    else snprintf(meta, sizeof(meta), "%s", ri.lastName);
    c.setFont(&FreeSans9pt7b);
    c.setTextColor(cfg::Colors::SUB);
    printFitted(meta, cfg::Layout::ROLE_LAST_META_Y, cfg::Colors::SUB);
  }

  display::renderBottomBar(bg, letter, m);
}

void drawRoleBottomBar(const netlink::RoleInfo& ri, char letter, const measure::Data& m) {
  display::renderBottomBar(ri.offline ? offlineBg(ri) : roleBg(ri), letter, m, false);
}

void drawInfo(const netlink::RoleInfo& ri, char letter, const measure::Data& m,
              uint8_t page, uint8_t alertIndex, bool piOnline,
              netlink::InfoAckResult ack) {
  if (!display::ready()) return;

  GFXcanvas16& c = display::canvas();
  const uint16_t bg = cfg::rgb565(15, 35, 70);
  const bool showAlert = ri.infoAlertCount > 0;
  const uint16_t alertBg = infoBackground(ri, alertIndex);
  page %= 2;
  c.fillScreen(bg);
  c.setTextColor(cfg::Colors::WHITE);
  c.setFont(&FreeSans12pt7b);
  c.setCursor(cfg::Screen::SAFE, cfg::Layout::ROLE_HEADER_Y);
  c.print("Info");
  c.setFont(&FreeSans9pt7b);
  const char* connection = ri.demoMode ? "DEMOMODUS" : piOnline ? "Pi online" : "Pi offline";
  c.setTextColor(ri.demoMode ? cfg::rgb565(255, 190, 60)
                             : piOnline ? cfg::Colors::GREY : cfg::rgb565(255, 100, 80));
  int16_t xb, yb;
  uint16_t w, h;
  c.getTextBounds(connection, 0, 0, &xb, &yb, &w, &h);
  c.setCursor(cfg::Screen::W - cfg::Screen::SAFE - (int)w, cfg::Layout::ROLE_HEADER_Y);
  c.print(connection);
  if (showAlert) {
    const uint8_t index = alertIndex % ri.infoAlertCount;
    const bool danger = ri.infoAlertLevels[index] == 2;
    c.fillScreen(alertBg);
    c.setFont(&FreeSans12pt7b);
    c.setTextColor(danger ? cfg::rgb565(255, 130, 120) : cfg::rgb565(255, 220, 100));
    printCentered(danger ? "STOERUNG" : "WARNUNG", 76);

    char count[24];
    snprintf(count, sizeof(count), "Meldung %u / %u", index + 1, ri.infoAlertTotal);
    c.setFont(&FreeSans9pt7b);
    c.setTextColor(cfg::Colors::WHITE);
    printCentered(count, 105);
    printAlertLines(ri.infoAlerts[index], 139, cfg::Colors::WHITE);

    const bool ackFeedbackRecent = ack.changedMs && millis() - ack.changedMs < 8000;
    c.setFont(&FreeSans9pt7b);
    c.setTextColor(ack.status == netlink::InfoAckStatus::FAILED && ackFeedbackRecent
                       ? cfg::rgb565(255, 120, 100) : cfg::Colors::WHITE);
    if (ack.status == netlink::InfoAckStatus::PENDING) {
      printCentered("Quittiere Meldungen...", 222);
    } else if (ack.status == netlink::InfoAckStatus::FAILED && ackFeedbackRecent) {
      printCentered("Quittierung fehlgeschlagen", 222);
    } else if (ack.status == netlink::InfoAckStatus::SUCCEEDED && ackFeedbackRecent) {
      printCentered(ack.acknowledged ? "Meldungen quittiert" : "Keine Meldungen quittiert", 222);
    } else {
      printCentered("Lang halten zum Bestaetigen", 222);
    }
  } else {
    c.setTextColor(cfg::Colors::WHITE);
    c.setFont(&FreeSans9pt7b);
    printCentered(page == 0 ? "Status" : "Pi-Vitaldaten", 62);
    if (page == 0) {
      char run[32];
      if (ri.demoMode) snprintf(run, sizeof(run), "Demolauf %u", ri.demoRound);
      else if (ri.attempt > 1) snprintf(run, sizeof(run), "Lauf %u / Versuch %u", ri.run, ri.attempt);
      else snprintf(run, sizeof(run), "Lauf %u", ri.run);
      c.setFont(&FreeSans12pt7b);
      c.setTextColor(cfg::Colors::WHITE);
      printCentered(run, 94);

      drawInfoTime(ri);

      c.setFont(&FreeSans9pt7b);
      c.setTextColor(ri.state == netlink::RoleInfo::RUNNING
                         ? cfg::rgb565(100, 255, 130)
                         : ri.state == netlink::RoleInfo::STOPPED
                             ? cfg::rgb565(255, 210, 80) : cfg::Colors::WHITE);
      printCentered(ri.state == netlink::RoleInfo::RUNNING ? "Lauf laeuft"
                    : ri.state == netlink::RoleInfo::STOPPED ? "Lauf beendet" : "Bereit", 168);
      drawInfoLanes(ri);
    } else {
      drawInfoPiVitals(ri);
    }
  }

  if (ri.demoMode) {
    c.setFont(&FreeSans9pt7b);
    c.setTextColor(cfg::rgb565(255, 190, 60));
    printCentered("DEMOMODUS", 248);
  }
  display::renderBottomBar(showAlert ? alertBg : bg, letter, m);
}

void drawInfoBottomBar(const netlink::RoleInfo& ri, char letter,
                       const measure::Data& m, uint8_t alertIndex) {
  display::renderBottomBar(infoBackground(ri, alertIndex), letter, m, false);
}

void drawInfoClock(const netlink::RoleInfo& ri) {
  if (!display::ready() || ri.state != netlink::RoleInfo::RUNNING) return;

  constexpr int timeTop = 108;
  constexpr int timeHeight = 50;
  GFXcanvas16& c = display::canvas();
  c.fillRect(0, timeTop, cfg::Screen::W, timeHeight, cfg::rgb565(15, 35, 70));
  drawInfoTime(ri);
  display::flushRows(timeTop, timeHeight);
}

void drawRoleClock(const netlink::RoleInfo& ri) {
  if (!display::ready()) return;
  if (ri.offline) {
    if (ri.role == netlink::RoleInfo::FINISH || (ri.role == netlink::RoleInfo::STARTER && ri.combo)) {
      drawLaneList(ri, offlineBg(ri));
      display::flushRows(cfg::Layout::STARTER_LIST_TOP,
                         cfg::Layout::STARTER_LIST_BOTTOM - cfg::Layout::STARTER_LIST_TOP);
      return;
    }
    drawTime(ri, offlineBg(ri));
    display::flushRows(cfg::Layout::ROLE_TIME_BAND_TOP, cfg::Layout::ROLE_TIME_BAND_H);
    return;
  }
  if (ri.role == netlink::RoleInfo::STARTER || ri.role == netlink::RoleInfo::FINISH) {
    drawLaneList(ri, roleBg(ri));
    display::flushRows(cfg::Layout::STARTER_LIST_TOP,
                       cfg::Layout::STARTER_LIST_BOTTOM - cfg::Layout::STARTER_LIST_TOP);
    return;
  }
  drawTime(ri, roleBg(ri));
  display::flushRows(cfg::Layout::ROLE_TIME_BAND_TOP, cfg::Layout::ROLE_TIME_BAND_H);
}

}  // namespace screens
