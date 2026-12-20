#pragma once
#include "Config.h"
struct Settings {
  uint32_t version = 2;
  uint16_t duration[cfg::count] = {};
  uint16_t warning[cfg::count] = {};
  uint16_t hold = 2000;
  uint8_t brightness = 3, speed = 35, volume = cfg::volume;
  char ssid[33] = "SIPORA", password[64] = "sipora123";
  constexpr Settings() {
    for (unsigned i=0; i<cfg::count; ++i) {
      duration[i]=cfg::stages[i].seconds;
      warning[i]=cfg::stages[i].warningSeconds;
    }
  }
  bool valid() const;
};
extern Settings settings;
bool loadSettings();
bool saveSettings(const Settings &candidate);
