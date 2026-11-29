#pragma once

#include <stdint.h>
#include <helpers/ui/DisplayDriver.h>
#include <helpers/CommonCLI.h>

class MyMesh;

class UITask {
  DisplayDriver* _display;
  MyMesh* _mesh;
  NodePrefs* _node_prefs;
  uint32_t _started_at;
  uint32_t _last_read;
  uint32_t _last_refresh;
  uint32_t _last_activity;
  uint32_t _last_rx_pkts;
  uint8_t _last_stored_posts;
  bool _last_ext_pwr;
  int _prevBtnState;
  bool _boot_done;
  bool _needs_refresh;
  char _version_info[32];

  void renderBootScreen();
  void renderStatusScreen();
  void renderCurrScreen();
public:
  UITask(DisplayDriver& display)
    : _display(&display), _mesh(NULL), _node_prefs(NULL),
      _started_at(0), _last_read(0), _last_refresh(0), _last_activity(0),
      _last_rx_pkts(0), _last_stored_posts(0), _last_ext_pwr(false),
      _prevBtnState(1), _boot_done(false), _needs_refresh(true) {
    _version_info[0] = 0;
  }
  void begin(MyMesh* mesh, const char* build_date, const char* firmware_version);

  void loop();
};
