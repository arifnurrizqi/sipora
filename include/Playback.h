#pragma once
#include <stdint.h>

// Status 0x42: byte rendah 1=memutar, 0=berhenti, 2=jeda.
// Jangan mulai timer bila modul belum pernah melaporkan pemutaran.
struct Playback {
  bool playing = false;
  uint8_t stopped = 0;
  constexpr bool sample(uint16_t value) {
    const uint8_t state = value & 0xff;
    if (state == 1) playing = true;
    if (state != 0 || !playing) stopped = 0;
    else ++stopped;
    return stopped >= 2;
  }
};
