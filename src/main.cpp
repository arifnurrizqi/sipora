#include <Arduino.h>
#include <Wire.h>
#include <RTClib.h>
#include <SPI.h>
#include <MD_Parola.h>
#include <MD_MAX72xx.h>

constexpr uint8_t CLK_PIN = 6;
constexpr uint8_t DATA_PIN = 7;
constexpr uint8_t CS_PIN = 10;
constexpr uint8_t MAX_DEVICES = 4;
constexpr uint8_t SDA_PIN = 4;
constexpr uint8_t SCL_PIN = 5;

MD_Parola display(MD_MAX72XX::FC16_HW, DATA_PIN, CLK_PIN, CS_PIN, MAX_DEVICES);
RTC_DS3231 rtc;
int lastSecond = -1;

void setup() {
  Serial.begin(115200);
  display.begin();
  display.setIntensity(3);
  display.displayClear();
  display.setTextAlignment(PA_CENTER);
  display.print("BOOT");
  delay(1000);

  Wire.begin(SDA_PIN, SCL_PIN);
  if (!rtc.begin()) {
    Serial.println("RTC tidak terdeteksi!");
    display.displayClear();
    display.print("ERROR");
    while (true) {
      delay(1000);
    }
  }

  Serial.println("RTC terdeteksi");
  if (rtc.lostPower()) {
    Serial.println("Mengatur RTC sesuai waktu kompilasi...");
    rtc.adjust(DateTime(F(__DATE__), F(__TIME__)));
  }
  display.displayClear();
}

void loop() {
  const DateTime now = rtc.now();
  if (now.second() != lastSecond) {
    lastSecond = now.second();
    const char separator = now.second() % 2 == 0 ? ':' : ' ';
    char timeBuffer[6];
    snprintf(timeBuffer, sizeof(timeBuffer), "%02d%c%02d",
             now.hour(), separator, now.minute());
    display.print(timeBuffer);
    Serial.printf("%02d/%02d/%04d %02d:%02d:%02d\n",
                  now.day(), now.month(), now.year(),
                  now.hour(), now.minute(), now.second());
  }
  delay(50);
}
