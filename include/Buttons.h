#pragma once
#include "Session.h"

struct Button {
  uint8_t pin;
  bool raw = false, stable = false, held = false;
  uint32_t changed = 0, pressedAt = 0;
  constexpr explicit Button(uint8_t gpio) : pin(gpio) {}

  constexpr Key update(bool pressed, uint32_t now) {
    if (pressed != raw) {
      raw = pressed;
      changed = now;
    }
    if (raw != stable && now - changed >= 30) {
      stable = raw;
      if (stable) {
        pressedAt = changed;
        held = false;
        return Key::Press;
      }
      if (!held) return changed - pressedAt >= 2000 ? Key::Hold : Key::Tap;
    }
    if (stable && raw && !held && now - pressedAt >= 2000) {
      held = true;
      return Key::Hold;
    }
    return Key::None;
  }
};
