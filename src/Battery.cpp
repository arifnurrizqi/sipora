#include <Arduino.h>
#include <Preferences.h>
#include <algorithm>
#include "Battery.h"
#include "Config.h"

namespace battery {
static Preferences nvs;
static bool writable, alarm;
static int gain=10000, rawMv;
static uint8_t lowCount;
static LevelFilter level;
static int slowSamples[21];
static unsigned slowCount;

void begin() {
  pinMode(cfg::batteryPin,INPUT);
  analogSetPinAttenuation(cfg::batteryPin,ADC_11db);
  writable=nvs.begin("sipora-batt",false);
  if(writable) {
    int saved=nvs.getInt("gain",10000);
    if(saved>=8000 && saved<=12000) gain=saved;
  }
}

int millivolts() { return (rawMv*gain+5000)/10000; }
int percent() { return level.displayed; }
bool low() { return alarm; }

void poll(uint32_t now) {
  static uint32_t last;
  static int samples[9];
  static unsigned count;
  if(now-last<50) return;
  last=now;
  const int reading=analogReadMilliVolts(cfg::batteryPin)*2;
  samples[count++]=reading;
  slowSamples[slowCount++]=reading;
  if(slowCount==21) {
    std::sort(slowSamples,slowSamples+21);
    level.sample((slowSamples[10]*gain+5000)/10000,now);
    slowCount=0;
  }
  level.tick(now);
  // Kalibrasi dan alarm tetap memakai median 9 sampel tanpa batas laju.
  if(count<9) return;
  count=0;
  std::sort(samples,samples+9);
  int median=samples[4];
  rawMv=(!rawMv || median<2000 || median>4500 || rawMv<2000 || rawMv>4500)
    ? median : (3*rawMv+median+2)/4;
  const int mv=millivolts();
  const bool invalid=estimate(mv)<0;
  if(invalid || mv>=3600) alarm=false;
  if(invalid || mv>3500) lowCount=0;
  else if(lowCount<10 && ++lowCount==10) alarm=true;
}

bool calibrate(int referenceMv) {
  if(!writable || (referenceMv && (rawMv<2000 || referenceMv<2500 || referenceMv>4250))) return false;
  const int next=referenceMv ? (referenceMv*10000+rawMv/2)/rawMv : 10000;
  if(next<8000 || next>12000 || nvs.putInt("gain",next)!=sizeof(int)) return false;
  gain=next;
  slowCount=0;
  level=LevelFilter{};
  alarm=false;
  lowCount=0;
  return true;
}
}
