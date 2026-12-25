#pragma once
#include "Session.h"
extern Session session;
extern const char *error;
const char *resetReason();
void advance(Key key, bool finished=false);
void portalBegin();
bool portalReady();
void portalLoop();
void logEvent(const char *message);
