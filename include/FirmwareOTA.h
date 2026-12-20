#pragma once
#include <WebServer.h>
namespace ota {
void verifyBoot(bool ready);
bool locked();
void tick();
int handle(WebServer &web,String &response);
uint32_t capacity();
}
