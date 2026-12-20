#include <Arduino.h>
#include "Buttons.h"
#include "Devices.h"

Session session;
Button up(cfg::up), down(cfg::down), nextButton(cfg::next);
const char *error = "ERROR AUDIO";

void setup() {
  Serial.begin(115200);
  pinMode(up.pin, INPUT_PULLUP);
  pinMode(down.pin, INPUT_PULLUP);
  pinMode(nextButton.pin, INPUT_PULLUP);
  if (!screen::begin()) {
    error = "ERROR RTC";
    session.phase = Phase::Fault;
  } else if (!audio::begin()) {
    session.phase = Phase::Fault;
  }
}

void loop() {
  const uint32_t now = millis();
  if (session.phase != Phase::Fault && session.phase != Phase::Done) {
    const auto event = audio::poll();
    if (event == audio::Event::Error) {
      session.phase = Phase::Fault;
    } else {
      if (up.update(digitalRead(up.pin) == LOW, now) == Key::Press) audio::volume(1);
      if (down.update(digitalRead(down.pin) == LOW, now) == Key::Press) audio::volume(-1);
      static bool suppressNext = false;
      const bool pressed = digitalRead(nextButton.pin) == LOW;
      if (session.phase != Phase::Idle && session.phase != Phase::Confirm && pressed)
        suppressNext = true;
      Key key = nextButton.update(pressed, now);
      if (suppressNext) {
        key = Key::None;
        if (!pressed && !nextButton.stable) suppressNext = false;
      }
      const auto track = session.update(now, key, event == audio::Event::Finished);
      if (track) audio::play(track);
    }
  }
  screen::render(session, now, error);
  delay(2);
}
