#include <Arduino.h>
#include <esp_system.h>
#include "Buttons.h"
#include "Devices.h"
#include "Portal.h"
#include "FirmwareOTA.h"
#include "Battery.h"

Session session;
VolumeKeys volumeKeys;
Button nextButton(cfg::next);
const char *error = "ERROR AUDIO";

const char *resetReason() {
  switch(esp_reset_reason()) {
    case ESP_RST_POWERON: return "POWER ON";
    case ESP_RST_EXT: return "EXTERNAL";
    case ESP_RST_SW: return "SOFTWARE";
    case ESP_RST_PANIC: return "PANIC";
    case ESP_RST_INT_WDT:
    case ESP_RST_TASK_WDT:
    case ESP_RST_WDT: return "WATCHDOG";
    case ESP_RST_BROWNOUT: return "BROWNOUT";
    default: return "LAINNYA";
  }
}

void advance(Key key, bool finished) {
  if (session.phase==Phase::Idle && audio::track()) return;
  const auto before=session.phase;
  const auto track=session.update(millis(),key,finished);
  if (track) audio::play(track);
  if (track || before!=session.phase || key==Key::Tap) {
    const char *labels[]={"Dipilih","Pembukaan","Hitung mundur","Alarm","Konfirmasi","Selesai","Gangguan"};
    char line[80];
    snprintf(line,sizeof line,"Tahap %u - %s",session.index+1,
      track && session.phase==Phase::Running ? "Pengingat" : labels[int(session.phase)]);
    logEvent(line);
  }
}

void setup() {
  Serial.begin(115200);
  if(!setCpuFrequencyMhz(80)) Serial.println("[Daya] Gagal mengatur CPU 80 MHz");
  Serial.printf("[Boot] Reset %s | CPU %u MHz\n",resetReason(),getCpuFrequencyMhz());
  const bool saved=loadSettings();
  session.config=&settings;
  battery::begin();
  pinMode(cfg::up, INPUT_PULLUP);
  pinMode(cfg::down, INPUT_PULLUP);
  pinMode(nextButton.pin, INPUT_PULLUP);
  if (!screen::begin()) {
    error = "ERROR RTC";
    session.phase = Phase::Fault;
  } else if (!audio::begin()) {
    session.phase = Phase::Fault;
  }
  portalBegin();
  delay(350);
  screen::finishBoot();
  ota::verifyBoot(portalReady() && session.phase!=Phase::Fault);
  logEvent(saved ? "Sistem dinyalakan" : "Gagal menyimpan konfigurasi");
  char boot[40];
  snprintf(boot,sizeof boot,"Penyebab reset: %s",resetReason());
  logEvent(boot);
  if (session.phase==Phase::Fault) logEvent(error);
}

void loop() {
  ota::tick();
  if(ota::locked()) {
    portalLoop();
    delay(2);
    return;
  }
  const uint32_t now = millis();
  battery::poll(now);
  const auto action=volumeKeys.read(digitalRead(cfg::up)==LOW,digitalRead(cfg::down)==LOW,now);
  if(action==VolumeAction::Battery) screen::showBattery();
  if (session.phase != Phase::Fault && session.phase != Phase::Done) {
    const auto event = audio::poll();
    if (event == audio::Event::Error) {
      session.phase = Phase::Fault;
      logEvent(error);
    } else {
      const bool plus=action==VolumeAction::Up, minus=action==VolumeAction::Down;
      if (plus || minus) {
        const int level=audio::currentVolume();
        if ((plus && level<30) || (minus && level>0)) audio::volume(plus ? 1 : -1);
        if (level!=audio::currentVolume() || now-(plus ? volumeKeys.up : volumeKeys.down).pressedAt<600) {
          screen::showVolume(audio::currentVolume());
          char line[48];
          snprintf(line,sizeof line,"VOL%c GPIO%u = %d",plus?'+':'-',plus?cfg::up:cfg::down,audio::currentVolume());
          logEvent(line);
        }
      }
      static bool suppressNext = false;
      const bool pressed = digitalRead(nextButton.pin) == LOW;
      if (session.phase != Phase::Idle && session.phase != Phase::Confirm && pressed)
        suppressNext = true;
      Key key = nextButton.update(pressed, now, settings.hold);
      if (suppressNext) {
        key = Key::None;
        if (!pressed && !nextButton.stable) suppressNext = false;
      }
      advance(key, event == audio::Event::Finished);
    }
  }
  portalLoop();
  if(!ota::locked()) screen::render(session, millis(), error);
  delay(2);
}
