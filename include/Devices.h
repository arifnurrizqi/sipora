#pragma once
#include "Session.h"

namespace audio {
bool begin();
void volume(int delta);
void play(uint16_t track);
enum class Event { None, Finished, Error };
Event poll();
}

namespace screen {
bool begin();
void render(const Session &session, uint32_t now, const char *error);
}
