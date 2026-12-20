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
int percent() { return estimate(millivolts()); }
bool low() { return alarm; }

void poll(uint32_t now) {
  static uint32_t last;
  static int samples[9];
  static unsigned count;
  if(now-last<50) return;
  last=now;
  samples[count++]=analogReadMilliVolts(cfg::batteryPin)*2;
  if(count<9) return;
  count=0;
  std::sort(samples,samples+9);
  int median=samples[4];
  rawMv=(!rawMv || median<2000 || median>4500 || rawMv<2000 || rawMv>4500)
    ? median : (3*rawMv+median+2)/4;
  if(percent()<0 || millivolts()>=3600) alarm=false;
  if(percent()<0 || millivolts()>3500) lowCount=0;
  else if(lowCount<10 && ++lowCount==10) alarm=true;
}

bool calibrate(int referenceMv) {
  if(!writable || (referenceMv && (rawMv<2000 || referenceMv<2500 || referenceMv>4250))) return false;
  const int next=referenceMv ? (referenceMv*10000+rawMv/2)/rawMv : 10000;
  if(next<8000 || next>12000 || nvs.putInt("gain",next)!=sizeof(int)) return false;
  gain=next;
  alarm=false;
  lowCount=0;
  return true;
}
}
