#pragma once
#include "Config.h"
template<class Seconds>
struct SettingsData {
  uint32_t version = 3;
  Seconds duration[cfg::count] = {};
  Seconds warning[cfg::count] = {};
  uint16_t hold = 2000;
  uint8_t brightness = 3, speed = 35, volume = cfg::volume;
  char ssid[33] = "SIPORA", password[64] = "sipora123";
  constexpr SettingsData() {
    for (unsigned i=0; i<cfg::count; ++i) {
      duration[i]=cfg::stages[i].seconds;
      warning[i]=cfg::stages[i].warningSeconds;
    }
  }
};
struct Settings : SettingsData<uint32_t> {
  bool valid() const;
};
extern Settings settings;
bool loadSettings();
bool saveSettings(const Settings &candidate);
