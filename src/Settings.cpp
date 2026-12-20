#include <Arduino.h>
#include <Preferences.h>
#include "Settings.h"

Settings settings;
static Preferences store;

bool Settings::valid() const {
  for (unsigned i=0; i<cfg::count; ++i)
    if (!warning[i] || warning[i]>=duration[i] || duration[i]>5999) return false;
  return version==1 && hold>=1000 && hold<=5000 && brightness<=15 &&
    speed>=15 && speed<=100 && volume<=30 && ssid[0] && !ssid[32] &&
    !password[63] && strlen(password)>=8;
}

bool saveSettings(const Settings &candidate) {
  if (!candidate.valid() || store.putBytes("config",&candidate,sizeof candidate)!=sizeof candidate)
    return false;
  settings=candidate;
  return true;
}

bool loadSettings() {
  bool opened=store.begin("sipora",false);
  Settings saved;
  if (opened && store.getBytesLength("config")==sizeof saved &&
      store.getBytes("config",&saved,sizeof saved)==sizeof saved && saved.valid()) {
    settings=saved;
    return true;
  }
  snprintf(settings.password,sizeof settings.password,"%08lX%04lX",
    (unsigned long)esp_random(),(unsigned long)(esp_random() & 65535));
  return opened && saveSettings(settings);
}
