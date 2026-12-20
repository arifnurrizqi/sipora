#include <Arduino.h>
#include "Buttons.h"
#include "Devices.h"
#include "Portal.h"

Session session;
Button up(cfg::up), down(cfg::down), nextButton(cfg::next);
const char *error = "ERROR AUDIO";

void advance(Key key, bool finished) {
  if (session.phase==Phase::Idle && audio::track()) return;
  const auto before=session.phase;
  const auto track=session.update(millis(),key,finished);
  if (track) audio::play(track);
  if (track || before!=session.phase || key==Key::Tap) {
    const char *labels[]={"Dipilih","Pembukaan","Hitung mundur","Alarm","Konfirmasi","Selesai","Gangguan"};
    char line[80];
    snprintf(line,sizeof line,"Tahap %u - %s",session.index+1,
      track && session.phase==Phase::Running ? "Pengingat" : labels[int(session.phase)]);
    logEvent(line);
  }
}

void setup() {
  Serial.begin(115200);
  const bool saved=loadSettings();
  session.config=&settings;
  pinMode(up.pin, INPUT_PULLUP);
  pinMode(down.pin, INPUT_PULLUP);
  pinMode(nextButton.pin, INPUT_PULLUP);
  if (!screen::begin()) {
    error = "ERROR RTC";
    session.phase = Phase::Fault;
  } else if (!audio::begin()) {
    session.phase = Phase::Fault;
  }
  portalBegin();
  logEvent(saved ? "Sistem dinyalakan" : "Gagal menyimpan konfigurasi");
  if (session.phase==Phase::Fault) logEvent(error);
}

void loop() {
  const uint32_t now = millis();
  if (session.phase != Phase::Fault && session.phase != Phase::Done) {
    const auto event = audio::poll();
    if (event == audio::Event::Error) {
      session.phase = Phase::Fault;
      logEvent(error);
    } else {
      if (up.update(digitalRead(up.pin) == LOW, now) == Key::Press) audio::volume(1);
      if (down.update(digitalRead(down.pin) == LOW, now) == Key::Press) audio::volume(-1);
      static bool suppressNext = false;
      const bool pressed = digitalRead(nextButton.pin) == LOW;
      if (session.phase != Phase::Idle && session.phase != Phase::Confirm && pressed)
        suppressNext = true;
      Key key = nextButton.update(pressed, now, settings.hold);
      if (suppressNext) {
        key = Key::None;
        if (!pressed && !nextButton.stable) suppressNext = false;
      }
      advance(key, event == audio::Event::Finished);
    }
  }
  portalLoop();
  screen::render(session, millis(), error);
  delay(2);
}
