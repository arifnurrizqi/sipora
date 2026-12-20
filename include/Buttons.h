#pragma once
#include "Session.h"

struct Button {
  uint8_t pin;
  bool raw = false, stable = false, held = false;
  uint32_t changed = 0, pressedAt = 0;
  constexpr explicit Button(uint8_t gpio) : pin(gpio) {}

  constexpr Key update(bool pressed, uint32_t now, uint16_t holdMs = 2000) {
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
      if (!held) return changed - pressedAt >= holdMs ? Key::Hold : Key::Tap;
    }
    if (stable && raw && !held && now - pressedAt >= holdMs) {
      held = true;
      return Key::Hold;
    }
    return Key::None;
  }
};

struct VolumeButton : Button {
  using Button::Button;
  uint32_t repeated = 0;
  constexpr bool step(bool pressed, uint32_t now) {
    const auto key = update(pressed,now);
    if (key != Key::Press && !(raw && stable && now-pressedAt >= 600 && now-repeated >= 180))
      return false;
    repeated = now;
    return true;
  }
};
