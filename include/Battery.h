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

// Jalur lambat khusus angka di header dan matriks.
struct LevelFilter {
  int displayed=-1, direction=0;
  int32_t averageUv=0;
  uint32_t changedAt=0;

  constexpr void sample(int mv,uint32_t now) {
    if(estimate(mv)<0) {
      displayed=-1;
      direction=0;
      return;
    }
    if(displayed<0) {
      averageUv=mv*1000;
      displayed=estimate(mv);
      changedAt=now;
    } else {
      // Bobot 5%. Mikrovolt menjaga presisi untuk perubahan kecil.
      averageUv+=(mv*1000-averageUv)/20;
    }
  }

  constexpr void tick(uint32_t now) {
    if(displayed<0 || now-changedAt<5000) return;
    const int target=estimate((averageUv+500)/1000);
    const int delta=target-displayed;
    if(!delta) return;
    const int step=delta>0 ? 1 : -1;
    // Mulai atau berbalik arah setelah selisih 2 poin, kecuali 0 dan 100.
    if(step!=direction && delta>-2 && delta<2 && target!=0 && target!=100) return;
    displayed+=step;
    direction=step;
    changedAt=now;
  }
};
}
