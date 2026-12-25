#include <Arduino.h>
#include <Preferences.h>
#include "Settings.h"

Settings settings;
static Preferences store;
using LegacySettings = SettingsData<uint16_t>;
static_assert(sizeof(LegacySettings)==132, "Format NVS lama berubah");
static constexpr char currentKey[]="config3";

bool Settings::valid() const {
  for (unsigned i=0; i<cfg::count; ++i)
    if (!warning[i] || warning[i]>=duration[i] || duration[i]>cfg::maxDuration) return false;
  return version==3 && hold>=1000 && hold<=5000 && brightness<=15 &&
    speed>=15 && speed<=100 && volume<=30 && ssid[0] && !ssid[32] &&
    !password[63] && strlen(password)>=8;
}

bool saveSettings(const Settings &candidate) {
  if (!candidate.valid() || store.putBytes(currentKey,&candidate,sizeof candidate)!=sizeof candidate)
    return false;
  settings=candidate;
  return true;
}

bool loadSettings() {
  if(!store.begin("sipora",false)) return false;
  Settings saved;
  if(store.getBytesLength(currentKey)==sizeof saved &&
     store.getBytes(currentKey,&saved,sizeof saved)==sizeof saved && saved.valid()) {
    settings=saved;
    return true;
  }
  LegacySettings old;
  if(store.getBytesLength("config")==sizeof old &&
     store.getBytes("config",&old,sizeof old)==sizeof old && (old.version==1 || old.version==2)) {
    for(unsigned i=0;i<cfg::count;++i) {
      saved.duration[i]=old.duration[i];
      saved.warning[i]=old.warning[i];
    }
    saved.hold=old.hold;
    saved.brightness=old.brightness;
    saved.speed=old.speed;
    saved.volume=old.volume;
    memcpy(saved.ssid,old.ssid,sizeof saved.ssid);
    if(old.version==2) memcpy(saved.password,old.password,sizeof saved.password);
    if(saved.valid()) settings=saved;
  }
  return saveSettings(settings);
}
