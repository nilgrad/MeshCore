#pragma once

#include <stdint.h>
#include <helpers/ui/BaseUITask.h>
#include <helpers/CommonCLI.h>

#ifdef UI_B1_ROOM_STATUS
struct ServerStatusInfo {
  uint8_t stored_posts;
  uint8_t max_posts;
  uint32_t uptime_secs;
  uint16_t batt_mv;
  bool ext_pwr;
  uint32_t rx_pkts;
  int16_t last_rssi;
  float last_snr;
};
typedef void (*ServerStatusFn)(ServerStatusInfo& out);
#endif

class UITask : public BaseUITask {
  unsigned long _next_read;
  int _prevBtnState;
  NodePrefs* _node_prefs;
  char _version_info[32];
  const char* _role_label;
  unsigned long _powering_off_at = 0;
  unsigned long _started_at = 0;
#ifdef UI_B1_ROOM_STATUS
  ServerStatusFn _status_fn = NULL;
  uint32_t _last_refresh = 0;
  uint32_t _last_activity = 0;
  uint32_t _last_rx_pkts = 0;
  uint8_t _last_stored_posts = 0;
  bool _last_ext_pwr = false;
  bool _boot_done = false;
  bool _needs_refresh = true;

  void renderBootScreen();
  void renderStatusScreen();
#endif

protected:
  long renderCurrScreen() override;

public:
  UITask(mesh::MainBoard* board, DisplayDriver* display) : BaseUITask(board, display) { _next_read = 0; }
#ifdef UI_B1_ROOM_STATUS
  void setStatusProvider(ServerStatusFn fn) { _status_fn = fn; }
#endif
  void begin(NodePrefs* node_prefs, const char* build_date, const char* firmware_version, const char* role_lbl);

  void loop() override;
};
