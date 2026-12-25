#pragma once
#include <stdint.h>

namespace cfg {
constexpr uint8_t up = 0, down = 1, next = 3;
constexpr uint8_t batteryPin = 4;
constexpr uint8_t sda = 8, scl = 9, clk = 6, data = 7, cs = 10;
constexpr uint8_t rx = 20, tx = 21;  // Dari sisi ESP32-C3
constexpr uint8_t volume = 15;
constexpr uint16_t beep = 13;
constexpr uint32_t maxDuration = 99 * 3600UL + 59 * 60UL + 59;

struct Stage {
  const char *name;
  uint16_t seconds;
  uint16_t warningSeconds; // Sisa waktu
  uint16_t intro, warning;
};

// NILAI UJI MEJA. Ganti durasi dan ambang sebelum penggunaan sebenarnya.
constexpr Stage stages[] = {
  {"TAHAP 1: LATIHAN NAPAS DALAM DAN GERAK PERGELANGAN KAKI", 60, 15, 1, 7},
  {"TAHAP 2: SETENGAH DUDUK", 60, 15, 2, 8},
  {"TAHAP 3: MIRING KANAN DAN KIRI", 60, 15, 3, 9},
  {"TAHAP 4: DUDUK BERSANDAR DAN DUDUK DI TEPI TEMPAT TIDUR", 60, 15, 4, 10},
  {"TAHAP 5: BERDIRI MANDIRI", 60, 15, 5, 11},
  {"TAHAP 6: BERJALAN PERLAHAN", 60, 15, 6, 12},
};
constexpr unsigned count = sizeof(stages) / sizeof(stages[0]);
constexpr bool valid(unsigned n) {
  return n == 0 || (stages[n-1].seconds <= maxDuration &&
      stages[n-1].warningSeconds > 0 &&
      stages[n-1].warningSeconds < stages[n-1].seconds && valid(n-1));
}
static_assert(count == 6 && valid(count), "Periksa durasi dan ambang tahap");
}
