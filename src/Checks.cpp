// Pengujian saat kompilasi, tanpa memakai RAM board.
#include "Buttons.h"
#include "Battery.h"
constexpr bool checkLevelFilter() {
  battery::LevelFilter f;
  const uint32_t start=0xffffff00U;
  f.sample(3780,start);
  for(unsigned i=1;i<=60;i++) {
    f.sample(i%2 ? 3730 : 3830,start+i*1050);
    f.tick(start+i*1050);
    if(f.displayed!=50) return false;
  }
  f.sample(0,0);
  if(f.displayed!=-1) return false;
  f.sample(3780,start);
  f.sample(3500,start+1050);
  f.tick(start+4999);
  if(f.displayed!=50) return false;
  f.tick(start+5000);
  f.tick(start+9999);
  if(f.displayed!=49) return false;
  f.tick(start+10000);
  if(f.displayed!=48) return false;
  f.sample(4200,start+11000);
  f.tick(start+15000);
  return f.displayed==49;
}
static_assert(checkLevelFilter(),"Filter level baterai gagal");
constexpr bool batteryKeys() {
  VolumeKeys keys;
  using A=VolumeAction;
  return keys.read(true,false,0)==A::None && keys.read(true,false,35)==A::None &&
    keys.read(true,true,110)==A::None && keys.read(true,true,145)==A::Battery &&
    keys.read(true,true,800)==A::None && keys.read(false,true,900)==A::None &&
    keys.read(false,true,1200)==A::None && keys.read(false,false,1250)==A::None &&
    keys.read(false,false,1290)==A::None && keys.read(false,true,1300)==A::None &&
    keys.read(false,true,1340)==A::None && keys.read(false,true,1460)==A::Down;
}
static_assert(batteryKeys(),"Kombinasi tombol baterai gagal");
static_assert(battery::estimate(4200)==100 && battery::estimate(3780)==50 &&
              battery::estimate(3500)==10 && battery::estimate(0)==-1,"Skala baterai gagal");
#include "Playback.h"

constexpr bool testPlayback() {
  Playback p;
  return !p.sample(0x0200) && !p.sample(0x0200) && !p.sample(0x0201) &&
    !p.sample(0x0200) && !p.sample(0x0202) && !p.sample(0x0200) && p.sample(0x0200);
}
constexpr bool testVolume() {
  VolumeButton b(cfg::up);
  return !b.step(true,0) && b.step(true,30) && !b.step(true,599) &&
    b.step(true,600) && !b.step(true,779) && b.step(true,780) &&
    !b.step(false,800) && !b.step(false,850) && !b.step(false,1100);
}
static_assert(testPlayback() && testVolume(), "Status audio atau tombol volume gagal");

constexpr bool testButtons() {
  Button b(cfg::next);
  return b.update(true, 0) == Key::None && b.update(false, 10) == Key::None &&
         b.update(true, 20) == Key::None && b.update(true, 50) == Key::Press &&
         b.update(false, 100) == Key::None && b.update(false, 130) == Key::Tap &&
         b.update(true, 200) == Key::None && b.update(true, 230) == Key::Press &&
         b.update(true, 2199) == Key::None && b.update(true, 2200) == Key::Hold &&
         b.update(false, 2400) == Key::None && b.update(false, 2430) == Key::None;
}

constexpr bool testSession() {
  Session s;
  for (unsigned i = 0; i < cfg::count; ++i) {
    if (s.index != i) return false;
    s.update(0, Key::Tap, false);
  }
  if (s.index != 0) return false;
  uint32_t t = 0xffffff00U; // Lewati rollover millis().
  for (unsigned i = 0; i < cfg::count; ++i) {
    const auto &stage = cfg::stages[i];
    if (stage.intro != i + 1 || stage.warning != i + 7 || cfg::beep != 13) return false;
    if (s.update(t, i ? Key::Press : Key::Hold, false) != stage.intro) return false;
    t += 100;
    s.update(t, Key::Tap, false);
    if (s.phase != Phase::Intro) return false;
    s.update(t, Key::None, true);
    if (s.remaining(t) != stage.seconds || s.phase != Phase::Running) return false;
    t += (stage.seconds - stage.warningSeconds) * 1000U;
    if (s.update(t-1, Key::Press, false) || s.update(t, Key::Hold, false) != stage.warning ||
        s.update(t+1, Key::Tap, true)) return false;
    if (s.phase != Phase::Running || !s.warned || s.remaining(t) != stage.warningSeconds)
      return false;
    t += stage.warningSeconds * 1000U;
    if (s.update(t, Key::Press, false) != cfg::beep || s.phase != Phase::Beep) return false;
    s.update(t+1, Key::Press, false);
    if (s.phase != Phase::Beep) return false;
    t += 1000;
    s.update(t, Key::None, true);
    if (i+1 < cfg::count && s.phase != Phase::Confirm) return false;
  }
  s.update(t, Key::Hold, false);
  return s.phase == Phase::Done;
}

static_assert(testButtons(), "Debounce atau tahan 2 detik gagal");
static_assert(testSession(), "Urutan sesi gagal");

constexpr bool customTimer() {
  Settings custom;
  custom.duration[3]=cfg::maxDuration;
  custom.warning[3]=72000;
  Session s;
  s.config=&custom;
  s.index=3;
  s.update(0,Key::Hold,false);
  s.update(7000,Key::None,true);
  const uint32_t warningAt=7000+(cfg::maxDuration-72000)*1000;
  return s.remaining(7000)==cfg::maxDuration && !s.update(warningAt-1,Key::Tap,false) &&
    s.update(warningAt,Key::None,false)==10 &&
    s.update(7000+cfg::maxDuration*1000,Key::None,false)==13;
}
static_assert(customTimer(), "Timer kustom gagal");
