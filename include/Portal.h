#pragma once
#include "Session.h"
extern Session session;
extern const char *error;
void advance(Key key, bool finished=false);
void portalBegin();
void portalLoop();
void logEvent(const char *message);
