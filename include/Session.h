#pragma once
#include "Config.h"

enum class Phase { Idle, Intro, Running, Beep, Confirm, Done, Fault };
enum class Key { None, Press, Tap, Hold };

struct Session {
  Phase phase = Phase::Idle;
  unsigned index = 0;
  uint32_t started = 0;
  bool warned = false;

  constexpr const cfg::Stage &stage() const { return cfg::stages[index]; }
  constexpr uint32_t remaining(uint32_t now) const {
    const uint32_t elapsed = (now - started) / 1000;
    return elapsed >= stage().seconds ? 0 : stage().seconds - elapsed;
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
        if (!warned && remaining(now) <= stage().warningSeconds) {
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
