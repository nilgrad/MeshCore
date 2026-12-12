#include "UITask.h"
#include "target.h"
#include <Arduino.h>
#include <helpers/CommonCLI.h>

#ifndef USER_BTN_PRESSED
#define USER_BTN_PRESSED LOW
#endif

#ifndef AUTO_OFF_MILLIS
#define AUTO_OFF_MILLIS      20000  // 20 seconds (0 = keep display always on)
#endif
#ifndef BOOT_SCREEN_MILLIS
#define BOOT_SCREEN_MILLIS   4000   // 4 seconds
#endif

#define POWEROFF_DELAY 3000

#ifdef UI_B1_ROOM_STATUS
#ifndef UI_REFRESH_MILLIS
#define UI_REFRESH_MILLIS    30000  // 30-second heartbeat (redraws sooner on new RX/post events)
#endif

#ifndef UI_EVENT_MIN_MILLIS
#define UI_EVENT_MIN_MILLIS  1000   // minimum 1 second between event-driven redraws
#endif

#ifndef UI_PIXEL_SHIFT_SECS
#define UI_PIXEL_SHIFT_SECS  60     // shift layout by 1px every 60s to reduce OLED burn-in
#endif

// Piecewise Li-ion / LiPo discharge curve (mV -> %)
static uint8_t battMilliVoltsToPercent(uint16_t mv) {
  static const uint16_t mv_table[] = { 3300, 3450, 3680, 3740, 3770, 3790, 3820, 3870, 3920, 3980, 4060, 4200 };
  static const uint8_t pct_table[] = {    0,    5,   10,   20,   30,   40,   50,   60,   70,   80,   90,  100 };
  const size_t n = sizeof(mv_table) / sizeof(mv_table[0]);

  if (mv <= mv_table[0]) return 0;
  if (mv >= mv_table[n - 1]) return 100;

  for (size_t i = 1; i < n; i++) {
    if (mv <= mv_table[i]) {
      uint16_t dv = mv_table[i] - mv_table[i - 1];
      uint8_t dp = pct_table[i] - pct_table[i - 1];
      return (uint8_t)(pct_table[i - 1] + ((uint32_t)(mv - mv_table[i - 1]) * dp) / dv);
    }
  }
  return 100;
}
#endif

// 'meshcore', 128x13px
static const uint8_t meshcore_logo [] PROGMEM = {
    0x3c, 0x01, 0xe3, 0xff, 0xc7, 0xff, 0x8f, 0x03, 0x87, 0xfe, 0x1f, 0xfe, 0x1f, 0xfe, 0x1f, 0xfe, 
    0x3c, 0x03, 0xe3, 0xff, 0xc7, 0xff, 0x8e, 0x03, 0x8f, 0xfe, 0x3f, 0xfe, 0x1f, 0xff, 0x1f, 0xfe, 
    0x3e, 0x03, 0xc3, 0xff, 0x8f, 0xff, 0x0e, 0x07, 0x8f, 0xfe, 0x7f, 0xfe, 0x1f, 0xff, 0x1f, 0xfc, 
    0x3e, 0x07, 0xc7, 0x80, 0x0e, 0x00, 0x0e, 0x07, 0x9e, 0x00, 0x78, 0x0e, 0x3c, 0x0f, 0x1c, 0x00, 
    0x3e, 0x0f, 0xc7, 0x80, 0x1e, 0x00, 0x0e, 0x07, 0x1e, 0x00, 0x70, 0x0e, 0x38, 0x0f, 0x3c, 0x00, 
    0x7f, 0x0f, 0xc7, 0xfe, 0x1f, 0xfc, 0x1f, 0xff, 0x1c, 0x00, 0x70, 0x0e, 0x38, 0x0e, 0x3f, 0xf8, 
    0x7f, 0x1f, 0xc7, 0xfe, 0x0f, 0xff, 0x1f, 0xff, 0x1c, 0x00, 0xf0, 0x0e, 0x38, 0x0e, 0x3f, 0xf8, 
    0x7f, 0x3f, 0xc7, 0xfe, 0x0f, 0xff, 0x1f, 0xff, 0x1c, 0x00, 0xf0, 0x1e, 0x3f, 0xfe, 0x3f, 0xf0, 
    0x77, 0x3b, 0x87, 0x00, 0x00, 0x07, 0x1c, 0x0f, 0x3c, 0x00, 0xe0, 0x1c, 0x7f, 0xfc, 0x38, 0x00, 
    0x77, 0xfb, 0x8f, 0x00, 0x00, 0x07, 0x1c, 0x0f, 0x3c, 0x00, 0xe0, 0x1c, 0x7f, 0xf8, 0x38, 0x00, 
    0x73, 0xf3, 0x8f, 0xff, 0x0f, 0xff, 0x1c, 0x0e, 0x3f, 0xf8, 0xff, 0xfc, 0x70, 0x78, 0x7f, 0xf8, 
    0xe3, 0xe3, 0x8f, 0xff, 0x1f, 0xfe, 0x3c, 0x0e, 0x3f, 0xf8, 0xff, 0xfc, 0x70, 0x3c, 0x7f, 0xf8, 
    0xe3, 0xe3, 0x8f, 0xff, 0x1f, 0xfc, 0x3c, 0x0e, 0x1f, 0xf8, 0xff, 0xf8, 0x70, 0x3c, 0x7f, 0xf8, 
};

void UITask::begin(NodePrefs* node_prefs, const char* build_date, const char* firmware_version, const char* role_lbl) {
  _prevBtnState = HIGH;
  uint32_t now = millis();
  _auto_off = now + AUTO_OFF_MILLIS;
  _started_at = now;
  _node_prefs = node_prefs;
  _role_label = role_lbl;

#ifdef UI_B1_ROOM_STATUS
  _last_refresh = now;
  _last_activity = now;
  _boot_done = false;
  _needs_refresh = true;
  if (_status_fn) {
    ServerStatusInfo st = {};
    _status_fn(st);
    _last_rx_pkts = st.rx_pkts;
    _last_stored_posts = st.stored_posts;
    _last_ext_pwr = st.ext_pwr;
  }
#endif

  _display->turnOn();

#if defined(PIN_USER_BTN) && defined(DISPLAY_CLASS)
  user_btn.begin();
#endif

  // strip off dash and commit hash without heap allocation
  // e.g: v1.19.0-abcdef -> v1.19.0
  char version[24];
  size_t i = 0;
  if (firmware_version) {
    while (firmware_version[i] != 0 && firmware_version[i] != '-' && i < sizeof(version) - 1) {
      version[i] = firmware_version[i];
      i++;
    }
  }
  version[i] = 0;

  // v1.19.0 (1 Jan 2025)
  snprintf(_version_info, sizeof(_version_info), "%s (%s)", version, build_date ? build_date : "");
}

#ifdef UI_B1_ROOM_STATUS
void UITask::renderBootScreen() {
  // meshcore logo
  _display->setColor(UIColor::corp_blue);
  int logoWidth = 128;
  _display->drawXbm((_display->width() - logoWidth) / 2, 3, meshcore_logo, logoWidth, 13);

  // meshcore website
  const char* website = "https://meshcore.io";
  _display->setColor(UIColor::primary_txt);
  _display->setTextSize(1);
  _display->drawTextCentered(_display->width() / 2, 22, website);

  // version info
  _display->setTextSize(1);
  _display->drawTextCentered(_display->width() / 2, 35, _version_info);

  // node type
  _display->drawTextCentered(_display->width() / 2, 48, _role_label);
}

void UITask::renderStatusScreen() {
  char line[40];
  char right[16];

  ServerStatusInfo st = {};
  if (_status_fn) {
    _status_fn(st);
  } else {
    st.uptime_secs = millis() / 1000UL;
  }
  uint8_t batt_pct = battMilliVoltsToPercent(st.batt_mv);

  // Subtle 3x3 pixel shift (0..2px on X and Y) every UI_PIXEL_SHIFT_SECS to reduce burn-in
  uint8_t shift_pos = (uint8_t)((st.uptime_secs / UI_PIXEL_SHIFT_SECS) % 9);
  int dx = (int)(shift_pos % 3);
  int dy = (int)(shift_pos / 3);
  const int content_w = _display->width() - 4;  // 124px usable width on 128x64 OLED

  _display->setTextSize(1);
  _display->setColor(UIColor::primary_txt);

  // Row 0: Room / Node Name (+ compact battery icon when running on battery)
  const char* name = (_node_prefs && _node_prefs->node_name[0]) ? _node_prefs->node_name : "Room Server";
  if (!st.ext_pwr && st.batt_mv > 0) {
    _display->drawTextEllipsized(dx, dy, content_w - 20, name);
    int icon_x = dx + content_w - 16;
    _display->drawRect(icon_x, dy, 14, 7);
    _display->fillRect(icon_x + 14, dy + 2, 2, 3);
    int fill_w = ((int)batt_pct * 10 + 50) / 100;
    if (fill_w > 0) {
      _display->fillRect(icon_x + 2, dy + 2, fill_w, 3);
    }
  } else {
    _display->drawTextEllipsized(dx, dy, content_w, name);
  }

  // Divider line
  _display->fillRect(dx, 9 + dy, content_w, 1);

  if (_node_prefs) {
    // Row 1: Radio Frequency (MHz) & Bandwidth (kHz)
    _display->setCursor(dx, 12 + dy);
    snprintf(line, sizeof(line), "%.3fMHz BW:%.1fk", _node_prefs->freq, _node_prefs->bw);
    _display->print(line);

    // Row 2: Spreading Factor, Coding Rate & TX Power
    _display->setCursor(dx, 22 + dy);
    snprintf(line, sizeof(line), "SF%u CR4/%u TX:%ddBm",
             (unsigned)_node_prefs->sf, (unsigned)_node_prefs->cr, (int)_node_prefs->tx_power_dbm);
    _display->print(line);
  }

  // Row 3: Stored Posts & RX Packet Count
  _display->setCursor(dx, 32 + dy);
  snprintf(line, sizeof(line), "Posts:%u/%u", (unsigned)st.stored_posts, (unsigned)st.max_posts);
  _display->print(line);

  if (st.rx_pkts < 10000UL) {
    snprintf(right, sizeof(right), "Rx:%lu", (unsigned long)st.rx_pkts);
  } else {
    snprintf(right, sizeof(right), "Rx:%luk", (unsigned long)(st.rx_pkts / 1000UL));
  }
  _display->drawTextRightAlign(dx + content_w, 32 + dy, right);

  // Row 4: Last Packet Signal Stats (RSSI / SNR)
  _display->setCursor(dx, 42 + dy);
  if (st.rx_pkts > 0) {
    snprintf(line, sizeof(line), "%ddBm SNR:%+.1fdB", (int)st.last_rssi, st.last_snr);
  } else {
    snprintf(line, sizeof(line), "RSSI:--  SNR:--");
  }
  _display->print(line);

  // Row 5: Uptime (left) & Battery / USB Voltage (right)
  _display->setCursor(dx, 52 + dy);
  if (st.uptime_secs >= 86400UL) {
    snprintf(line, sizeof(line), "Up %lud%02luh",
             (unsigned long)(st.uptime_secs / 86400UL), (unsigned long)((st.uptime_secs % 86400UL) / 3600UL));
  } else if (st.uptime_secs >= 3600UL) {
    snprintf(line, sizeof(line), "Up %luh%02lum",
             (unsigned long)(st.uptime_secs / 3600UL), (unsigned long)((st.uptime_secs % 3600UL) / 60UL));
  } else {
    snprintf(line, sizeof(line), "Up %lum", (unsigned long)(st.uptime_secs / 60UL));
  }
  _display->print(line);

  if (st.ext_pwr) {
    if (st.batt_mv > 0) {
      snprintf(right, sizeof(right), "USB %u.%02uV",
               (unsigned)(st.batt_mv / 1000U), (unsigned)((st.batt_mv % 1000U) / 10U));
    } else {
      snprintf(right, sizeof(right), "USB");
    }
  } else if (st.batt_mv > 0) {
    snprintf(right, sizeof(right), "%u%% %u.%02uV",
             (unsigned)batt_pct,
             (unsigned)(st.batt_mv / 1000U), (unsigned)((st.batt_mv % 1000U) / 10U));
  } else {
    snprintf(right, sizeof(right), "--.-V");
  }
  _display->drawTextRightAlign(dx + content_w, 52 + dy, right);
}
#endif

long UITask::renderCurrScreen() {
#ifdef UI_B1_ROOM_STATUS
  if (!_boot_done) {
    renderBootScreen();
  } else if (_powering_off_at > 0) {
    _display->setColor(UIColor::corp_blue);
    int logoWidth = 128;
    _display->drawXbm((_display->width() - logoWidth) / 2, 3, meshcore_logo, logoWidth, 13);
    _display->setColor(UIColor::primary_txt);
    _display->setTextSize(1);
    _display->drawTextCentered(_display->width() / 2, 22, "https://meshcore.io");
    _display->drawTextCentered(_display->width() / 2, 48, "Turning OFF");
  } else {
    renderStatusScreen();
  }
  return UI_REFRESH_MILLIS;
#else
  char tmp[80];
  if (millis() < _started_at + BOOT_SCREEN_MILLIS) { // boot screen
    // meshcore logo
    _display->setColor(UIColor::corp_blue);
    int logoWidth = 128;
    _display->drawXbm((_display->width() - logoWidth) / 2, 3, meshcore_logo, logoWidth, 13);

    // meshcore website
    const char* website = "https://meshcore.io";
    _display->setColor(UIColor::primary_txt);
    _display->setTextSize(1);
    _display->drawTextCentered(_display->width() / 2, 22, website);

    // version info
    _display->setTextSize(1);
    _display->drawTextCentered(_display->width() / 2, 35, _version_info);

    // node type
    _display->drawTextCentered(_display->width() / 2, 48, _role_label);
  } else if (_powering_off_at > 0) {
    // meshcore logo
    _display->setColor(UIColor::corp_blue);
    int logoWidth = 128;
    _display->drawXbm((_display->width() - logoWidth) / 2, 3, meshcore_logo, logoWidth, 13);

    // meshcore website
    const char* website = "https://meshcore.io";
    _display->setColor(UIColor::primary_txt);
    _display->setTextSize(1);
    _display->drawTextCentered(_display->width()/ 2, 22, website);

    // Powering off
    const char* poweroff_string = "Turning OFF";
    uint16_t poffWidth = _display->getTextWidth(poweroff_string);
    _display->setCursor((_display->width() - poffWidth) / 2, 48);
    _display->drawTextCentered(_display->width()/2, 48, poweroff_string);
  } else {
    _display->setCursor(0, 0);
    _display->setTextSize(1);
    _display->setColor(UIColor::primary_txt);
    _display->print(_node_prefs->node_name);

    // freq / sf
    _display->setCursor(0, 20);
    sprintf(tmp, "FREQ: %06.3f SF%d", _node_prefs->freq, _node_prefs->sf);
    _display->print(tmp);

    // bw / cr
    _display->setCursor(0, 30);
    sprintf(tmp, "BW: %03.2f CR: %d", _node_prefs->bw, _node_prefs->cr);
    _display->print(tmp);
  }
  return 1000;   // 1 sec interval
#endif
}

void UITask::loop() {
#if defined(PIN_USER_BTN) && defined(DISPLAY_CLASS)
  int ev = user_btn.check();
  if (ev == BUTTON_EVENT_CLICK) {
    if (_display->isOn()) {
      // TODO: any action ?
    } else {
      _display->turnOn();
    }
    _auto_off = millis() + AUTO_OFF_MILLIS;   // extend auto-off timer
  #ifdef UI_B1_ROOM_STATUS
    _last_activity = millis();
    _needs_refresh = true;
  #endif
  } else if (ev == BUTTON_EVENT_LONG_PRESS) {
      _display->turnOn();
      Serial.println("Powering Off");
      _powering_off_at = millis() + POWEROFF_DELAY;
  #ifdef UI_B1_ROOM_STATUS
      _needs_refresh = true;
  #endif
  }
#endif

#ifdef UI_B1_ROOM_STATUS
  uint32_t now = millis();
  if (!_boot_done && (uint32_t)(now - _started_at) >= (uint32_t)BOOT_SCREEN_MILLIS) {
    _boot_done = true;
    _needs_refresh = true;
  }

  if (_display->isOn()) {
    bool event_dirty = false;
    ServerStatusInfo st = {};
    if (_boot_done && _status_fn) {
      _status_fn(st);
      if (st.rx_pkts != _last_rx_pkts
          || st.stored_posts != _last_stored_posts
          || st.ext_pwr != _last_ext_pwr) {
        event_dirty = true;
      }
    }

    uint32_t since_refresh = (uint32_t)(now - _last_refresh);
    bool due = _needs_refresh
            || since_refresh >= (uint32_t)UI_REFRESH_MILLIS
            || (event_dirty && since_refresh >= (uint32_t)UI_EVENT_MIN_MILLIS);

    if (due) {
      if (_status_fn) {
        if (!_boot_done) _status_fn(st);
        _last_rx_pkts = st.rx_pkts;
        _last_stored_posts = st.stored_posts;
        _last_ext_pwr = st.ext_pwr;
      }
      _display->startFrame();
      renderCurrScreen();
      _display->endFrame();

      _last_refresh = now;
      _needs_refresh = false;
    }

  #if AUTO_OFF_MILLIS > 0
    if ((uint32_t)(now - _last_activity) >= (uint32_t)AUTO_OFF_MILLIS) {
      _display->turnOff();
    }
  #endif
  }
#else
  BaseUITask::loop();
#endif

  if (_powering_off_at > 0) { // power off timer armed
#if defined(LED_PIN) && defined(LED_STATE_ON)
    digitalWrite(LED_PIN, LED_STATE_ON); // switch on the led until poweroff
    delay(1000);
    digitalWrite(LED_PIN, !LED_STATE_ON); // off LED
#endif
    if (millis() > _powering_off_at) {
      _board->powerOff();  // should not return
    }
  }
}
