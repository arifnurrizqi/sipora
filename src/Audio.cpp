#include <Arduino.h>
#include <DFRobotDFPlayerMini.h>
#include "Devices.h"

namespace audio {
static DFRobotDFPlayerMini player;
static int level = cfg::volume;
static uint16_t active = 0;
static uint32_t sent = 0;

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
  // Perintah playMp3Folder mengganti audio aktif, termasuk pengingat.
  player.playMp3Folder(track);
  active = track;
  sent = millis();
  Serial.printf("Mulai /MP3/%04u.mp3\n", track);
}

Event poll() {
  while (player.available()) {
    const auto type = player.readType();
    const int value = player.read();
    if (type == DFPlayerCardRemoved || type == DFPlayerError || type == WrongStack) {
      Serial.printf("DFPlayer error %d (%d)\n", type, value);
      stop();
      return Event::Error;
    }
    // Abaikan notifikasi ganda dari trek sebelumnya saat transisi.
    if (type == DFPlayerPlayFinished && active && millis() - sent >= 150) {
      Serial.printf("Selesai /MP3/%04u.mp3 setelah %lu ms\n", active,
                    static_cast<unsigned long>(millis() - sent));
      active = 0;
      return Event::Finished;
    }
  }
  if (active && millis() - sent > (active == cfg::beep ? 15000UL : 300000UL)) {
    stop();
    return Event::Error;
  }
  return Event::None;
}
}
