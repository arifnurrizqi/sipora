#pragma once
#include <stdint.h>

namespace battery {
void begin();
void poll(uint32_t now);
int millivolts();
int percent();
bool low();
bool calibrate(int referenceMv);

// Perkiraan satu sel Li-ion 4,2 V. Interpolasi linier antar titik.
constexpr int estimate(int mv) {
  constexpr int curve[]={3200,3500,3600,3670,3730,3780,3830,3900,3990,4090,4200};
  if(mv<2000 || mv>4400) return -1;
  if(mv<=curve[0]) return 0;
  for(int i=1;i<=10;i++) if(mv<=curve[i])
    return (i-1)*10 + (mv-curve[i-1])*10/(curve[i]-curve[i-1]);
  return 100;
}
}
