#pragma once
#include "Settings.h"

enum class Phase { Idle, Intro, Running, Beep, Confirm, Done, Fault };
enum class Key { None, Press, Tap, Hold };

struct Session {
  const Settings *config = nullptr;
  constexpr uint16_t duration() const { return config ? config->duration[index] : stage().seconds; }
  constexpr uint16_t threshold() const { return config ? config->warning[index] : stage().warningSeconds; }
  Phase phase = Phase::Idle;
  unsigned index = 0;
  uint32_t started = 0;
  bool warned = false;

  constexpr const cfg::Stage &stage() const { return cfg::stages[index]; }
  constexpr uint32_t remaining(uint32_t now) const {
    const uint32_t elapsed = (now - started) / 1000;
    return elapsed >= duration() ? 0 : duration() - elapsed;
  }

  // Nilai kembali adalah nomor audio baru. Nol berarti tidak ada perintah.
  constexpr uint16_t update(uint32_t now, Key key, bool finished) {
    switch (phase) {
      case Phase::Idle:
        if (key == Key::Tap) index = (index + 1) % cfg::count;
        if (key != Key::Hold) break;
        phase = Phase::Intro;
        return stage().intro;
      case Phase::Intro:
        if (finished) {
          started = now;
          warned = false;
          phase = Phase::Running;
        }
        break;
      case Phase::Running:
        if (!remaining(now)) {
          phase = Phase::Beep;
          return cfg::beep;
        }
        if (!warned && remaining(now) <= threshold()) {
          warned = true;
          return stage().warning;
        }
        break;
      case Phase::Beep:
        if (finished) phase = index + 1 == cfg::count ? Phase::Done : Phase::Confirm;
        break;
      case Phase::Confirm:
        if (key == Key::Press) {
          ++index;
          phase = Phase::Intro;
          return stage().intro;
        }
        break;
      case Phase::Done:
      case Phase::Fault:
        break;
    }
    return 0;
  }
};
