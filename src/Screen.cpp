#include <Arduino.h>
#include <Wire.h>
#include <RTClib.h>
#include <SPI.h>
#include <MD_Parola.h>
#include "Devices.h"
#include "Battery.h"

namespace screen {
static MD_Parola matrix(MD_MAX72XX::FC16_HW, cfg::data, cfg::clk, cfg::cs, 4);
static RTC_DS3231 rtc;
static char rtcInfo[96] = "Belum diperiksa";
const char *rtcDiagnostic() { return rtcInfo; }
static char digits[8];

static uint32_t testAt;
static bool testing, refresh;
static uint32_t volumeAt;
static bool showingVolume;
static bool showingBattery, lowMessage;
static uint32_t batteryAt, lowAt;
static bool lowShown;
void showBattery() {
  showingVolume=testing=lowMessage=false;
  showingBattery=true;
  batteryAt=millis();
  const int level=battery::percent();
  if(level>=0) snprintf(digits,sizeof digits,"%d%%",level);
  else strcpy(digits,"--%");
  matrix.displayClear();
  matrix.setTextAlignment(PA_CENTER);
  matrix.print(digits);
}
void progress(int percent) {
  showingBattery=lowMessage=false;
  showingVolume=testing=false;
  snprintf(digits,sizeof digits,"%d%%",percent);
  matrix.displayClear();
  matrix.setTextAlignment(PA_CENTER);
  matrix.print(digits);
}
void showVolume(int level) {
  showingBattery=lowMessage=false;
  showingVolume=true;
  volumeAt=millis();
  snprintf(digits,sizeof digits,"V%02d",level);
  matrix.displayClear();
  matrix.setTextAlignment(PA_CENTER);
  matrix.print(digits);
}
uint32_t clockTime() { return rtc.now().unixtime(); }
void sync(uint32_t epoch) { rtc.adjust(DateTime(epoch)); }
void apply() { matrix.setIntensity(settings.brightness); refresh=true; }
void finishBoot() { matrix.displayClear(); apply(); }
void test() {
  showingBattery=lowMessage=false;
  testing=true;
  testAt=millis();
  matrix.displayClear();
  matrix.print("8888");
}

bool begin() {
  matrix.begin();
  matrix.setIntensity(0);
  matrix.setTextAlignment(PA_CENTER);
  matrix.print("BOOT");
  delay(1000);  // Sama dengan urutan boot pada program uji RTC.
  bool busReady = false;
  for (int attempt = 1; attempt <= 5; ++attempt) {
    if (attempt > 1) delay(250);
    if (!busReady) busReady = Wire.begin(cfg::sda, cfg::scl, 100000);
    if (!busReady) {
      snprintf(rtcInfo, sizeof rtcInfo, "Wire.begin gagal (SDA %u, SCL %u)", cfg::sda, cfg::scl);
    } else {
      Wire.beginTransmission(0x68);
      const uint8_t result = Wire.endTransmission();
      if (result != 0) {
        snprintf(rtcInfo, sizeof rtcInfo, "0x68 gagal, kode %u | SDA %u=%d SCL %u=%d",
                 result, cfg::sda, digitalRead(cfg::sda), cfg::scl, digitalRead(cfg::scl));
      } else if (!rtc.begin(&Wire)) {
        snprintf(rtcInfo, sizeof rtcInfo, "0x68 merespons, inisialisasi RTClib gagal");
      } else {
        snprintf(rtcInfo, sizeof rtcInfo, "0x68 terdeteksi pada percobaan %d", attempt);
        Serial.printf("[RTC] %s\n", rtcInfo);
        if (rtc.lostPower()) rtc.adjust(DateTime(F(__DATE__), F(__TIME__)));
        matrix.displayClear();
        return true;
      }
    }
    Serial.printf("[RTC %d/5] %s\n", attempt, rtcInfo);
  }
  return false;
}

void render(const Session &s, uint32_t now, const char *error) {
  static Phase previous = Phase::Idle;
  static unsigned index = cfg::count;
  static uint32_t since = 0, sampled = 0;
  static bool scrolling = false;
  static int last = -1;
  if(showingBattery) {
    if(now-batteryAt<3000 && s.phase!=Phase::Fault && s.phase!=Phase::Beep) return;
    showingBattery=false;
    refresh=true;
  }
  if (showingVolume) {
    if (now-volumeAt<1000 && s.phase!=Phase::Fault && s.phase!=Phase::Done) return;
    showingVolume=false;
    refresh=true;
  }
  if (testing && s.phase == Phase::Idle && now-testAt<2000) return;
  const bool canNotify=s.phase==Phase::Idle || (s.phase==Phase::Running && !s.warned);
  if(!battery::low()) lowShown=false;
  if(lowMessage) {
    if(canNotify && battery::low() && !matrix.displayAnimate()) return;
    lowMessage=false;
    refresh=true;
  }
  if(canNotify && battery::low() && (!lowShown || now-lowAt>=60000)) {
    lowAt=now;
    lowMessage=lowShown=true;
    matrix.displayClear();
    matrix.displayScroll("LOW BATTERY",PA_LEFT,PA_SCROLL_LEFT,35);
    return;
  }
  const bool changed = refresh || testing || previous != s.phase || index != s.index;
  const bool alternate = s.phase == Phase::Idle || s.phase == Phase::Running;
  testing=refresh=false;
  if (changed) {
    scrolling = s.phase != Phase::Running && s.phase != Phase::Beep &&
                (s.phase != Phase::Idle || index != cfg::count);
    previous = s.phase;
    index = s.index;
    since = now;
    last = -1;
    matrix.displayClear();
  } else if (s.phase == Phase::Running && s.warned) {
    // Pertahankan timer sejak pengingat berbunyi hingga beep.
    if (scrolling) {
      scrolling = false;
      matrix.displayClear();
      last = -1;
    }
  } else if (scrolling) {
    if (!matrix.displayAnimate()) return;
    if (!alternate) {
      matrix.displayReset();
      return;
    }
    scrolling = false;
    since = now;
    last = -1;
  } else if (alternate && now - since >= 5000 &&
             (s.phase == Phase::Idle || s.remaining(now) > 5)) {
    scrolling = true;
  }

  if (scrolling) {
    const char *text = s.stage().name;
    if (s.phase == Phase::Confirm) text = "KONFIRMASI";
    if (s.phase == Phase::Done) text = "SELESAI";
    if (s.phase == Phase::Fault) text = error;
    matrix.displayScroll(text, PA_LEFT, PA_SCROLL_LEFT, settings.speed);
    return;
  }

  if (s.phase == Phase::Idle) {
    if (last >= 0 && now - sampled < 100) return;
    sampled = now;
    const DateTime t = rtc.now();
    if (last == t.second()) return;
    last = t.second();
    snprintf(digits, sizeof digits, "%02d%c%02d", t.hour(), last % 2 ? ' ' : ':', t.minute());
    Serial.printf("%02d/%02d/%04d %02d:%02d:%02d\n", t.day(), t.month(), t.year(),
                  t.hour(), t.minute(), last);
  } else {
    const int left = s.phase == Phase::Beep ? 0 : s.remaining(now);
    if (last == left) return;
    last = left;
    if(left>=3600) snprintf(digits,sizeof digits,"%02dH%02d",left/3600,left/60%60);
    else snprintf(digits,sizeof digits,"%02d:%02d",left/60,left%60);
  }
  matrix.setTextAlignment(PA_CENTER);
  matrix.print(digits);
}
}
