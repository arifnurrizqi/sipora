#pragma once
#include "Session.h"

namespace audio {
int currentVolume();
int track();
void stop();
bool begin();
void volume(int delta);
void play(uint16_t track);
enum class Event { None, Finished, Error };
Event poll();
}

namespace screen {
void finishBoot();
void showBattery();
void progress(int percent);
void showVolume(int level);
const char *rtcDiagnostic();
uint32_t clockTime();
void sync(uint32_t epoch);
void test();
void apply();
bool begin();
void render(const Session &session, uint32_t now, const char *error);
}
