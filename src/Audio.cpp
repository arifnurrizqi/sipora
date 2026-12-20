#include <Arduino.h>
#include <DFRobotDFPlayerMini.h>
#include "Devices.h"
#include "Playback.h"

namespace audio {
static DFRobotDFPlayerMini player;
static int level = cfg::volume;
static uint16_t active = 0;
static uint32_t sent = 0;
static Playback playback;
static uint32_t queried;
static bool waiting;

int currentVolume() { return level; }
int track() { return active; }
void stop() { player.stop(); active=0; }

bool begin() {
  level=settings.volume;
  Serial1.begin(9600, SERIAL_8N1, cfg::rx, cfg::tx);
  if (!player.begin(Serial1, true, true)) return false;
  // Setelah verifikasi kartu, gunakan mode tanpa ACK tanpa reset kedua.
  player.begin(Serial1, false, false);
  player.volume(level);
  return true;
}

void volume(int delta) {
  level = constrain(level + delta, 0, 30);
  player.volume(level);
  Serial.printf("Volume %d\n", level);
}

void play(uint16_t track) {
  if (active && track == cfg::beep) {
    Serial.printf("MP3 %04u belum selesai setelah %lu ms. Perbesar warningSeconds jika narasi terpotong.\n",
                  active, static_cast<unsigned long>(millis() - sent));
  }
  // File di root dipilih berdasarkan indeks kartu, bukan nama berkas.
  player.play(track);
  active = track;
  sent = millis();
  playback = {};
  queried = sent;
  waiting = false;
  Serial.printf("Mulai trek %u\n", track);
}

Event poll() {
  while (player.available()) {
    const auto type = player.readType();
    const int value = player.read();
    if (type == DFPlayerCardRemoved || type == DFPlayerError || type == WrongStack) {
      Serial.printf("DFPlayer error %d (%d), trek %u\n", type, value, active);
      stop();
      return Event::Error;
    }
    bool finished = type == DFPlayerPlayFinished;
    if (active && waiting && type == DFPlayerFeedBack && player.readCommand() == 0x42) {
      waiting = false;
      finished = playback.sample(value);
      if (finished || !playback.playing || millis()-sent < 1500)
        Serial.printf("[Audio] trek %u status 0x%04X\n",active,value);
    }
    if (finished && active && millis() - sent >= 150) {
      Serial.printf("Selesai trek %u setelah %lu ms\n", active,
                    static_cast<unsigned long>(millis() - sent));
      active = 0;
      return Event::Finished;
    }
  }
  if (active && millis() - sent > (active == cfg::beep ? 15000UL : 300000UL)) {
    Serial.printf("[Audio] Timeout trek %u, pernah aktif=%d\n",active,playback.playing);
    stop();
    return Event::Error;
  }
  if (active && millis()-queried >= 500) {
    // Query 0x42 tanpa ACK. Baca jawaban lewat poll agar tombol tetap responsif.
    static const uint8_t query[] = {0x7e,0xff,6,0x42,0,0,0,0xfe,0xb9,0xef};
    Serial1.write(query,sizeof query);
    queried = millis();
    waiting = true;
  }
  return Event::None;
}
}
