#include <Arduino.h>
#include <WiFi.h>
#include <esp_wifi.h>
#include <WebServer.h>
#include <DNSServer.h>
#include <RTClib.h>
#include <cJSON.h>
#include "Portal.h"
#include "Devices.h"
#include "FirmwareOTA.h"
#include "Version.h"
#include "Battery.h"

extern const char page[] asm("_binary_data_index_html_start");
static WebServer web(80);
static DNSServer dns;
static SemaphoreHandle_t pending, completed;
static String response;
static int code;
static char history[16][96];
static unsigned cursor;
static bool rtcOK, audioOK, ready;
static String liveSsid;
static bool dnsReady;
static const char *apStatus="Belum dimulai";

void logEvent(const char *message) {
  char *line=history[cursor++%16];
  snprintf(line,96,"+%lus  %s",millis()/1000UL,message);
  Serial.println(line);
}

static void status() {
  cJSON *j=cJSON_CreateObject();
  auto num=[&](const char *key,double v){cJSON_AddNumberToObject(j,key,v);};
  num("phase",int(session.phase)); num("index",session.index);
  num("left",session.phase==Phase::Running ? session.remaining(millis()) :
    (session.phase==Phase::Idle || session.phase==Phase::Intro ? session.duration() : 0));
  num("warning",session.phase==Phase::Running && session.warned);
  num("volume",audio::currentVolume()); num("track",audio::track());
  num("battery",battery::percent()); num("lowBattery",battery::low());
  num("batteryMv",battery::millivolts());
  num("brightness",settings.brightness); num("speed",settings.speed);
  num("hold",settings.hold); num("defaultVolume",settings.volume);
  num("heap",ESP.getFreeHeap()); num("uptime",millis()/1000);
  num("cpuMHz",getCpuFrequencyMhz());
  cJSON_AddStringToObject(j,"resetReason",resetReason());
  num("clients",WiFi.softAPgetStationNum());
  num("buttons",(!digitalRead(cfg::up)) | ((!digitalRead(cfg::down))<<1) | ((!digitalRead(cfg::next))<<2));
  num("audio",audioOK && session.phase!=Phase::Fault);
  num("clock",rtcOK ? screen::clockTime() : 0);
  cJSON_AddStringToObject(j,"rtcInfo",screen::rtcDiagnostic());
  num("updating",ota::locked());
  num("capacity",ota::capacity());
  cJSON_AddStringToObject(j,"version",SIPORA_VERSION);
  cJSON_AddStringToObject(j,"live",liveSsid.c_str());
  cJSON *rows=cJSON_AddArrayToObject(j,"rows");
  for (unsigned i=0;i<cfg::count;i++) {
    cJSON *row=cJSON_CreateArray();
    cJSON_AddItemToArray(rows,row);
    cJSON_AddItemToArray(row,cJSON_CreateString(cfg::stages[i].name));
    cJSON_AddItemToArray(row,cJSON_CreateNumber(settings.duration[i]));
    cJSON_AddItemToArray(row,cJSON_CreateNumber(settings.warning[i]));
  }
  auto logs=cJSON_AddArrayToObject(j,"logs");
  for(unsigned i=0;i<16 && i<cursor;i++)
    cJSON_AddItemToArray(logs,cJSON_CreateString(history[(cursor-1-i)%16]));
  char *body=cJSON_PrintUnformatted(j);
  response=body ? body : "{}";
  cJSON_free(body);
  cJSON_Delete(j);
}

static long number(String name,long low,long high) {
  String s=web.arg(name);
  if(!s.length() || s.length()>10) return -1;
  for(unsigned i=0;i<s.length();i++) if(!isDigit(s[i])) return -1;
  long long n=strtoll(s.c_str(),nullptr,10);
  return n>=low && n<=high ? long(n) : -1;
}

static int configure(bool reset) {
  Settings next=reset ? Settings{} : settings;
  if(reset) {
    strcpy(next.ssid,settings.ssid);
    strcpy(next.password,settings.password);
  } else {
    for(int i=0;i<6;i++) {
      const long duration=number("d"+String(i),2,cfg::maxDuration);
      const long warning=number("w"+String(i),1,cfg::maxDuration-1);
      if(duration<0 || warning<0 || warning>=duration) return 400;
      next.duration[i]=duration;
      next.warning[i]=warning;
    }
    next.brightness=number("brightness",0,15);
    next.speed=number("speed",15,100);
    next.volume=number("defaultVolume",0,30);
    next.hold=number("hold",1000,5000);
  }
  if(!next.valid()) return 400;
  if(!saveSettings(next)) return 500;
  screen::apply();
  audio::volume(settings.volume-audio::currentVolume());
  logEvent(reset ? "Pengaturan awal dipulihkan" : "Konfigurasi disimpan");
  return 200;
}

static int command() {
  if(ota::locked()) return 409;
  String action=web.arg("action");
  if(action=="clear") { cursor=0; return 200; }
  if(session.phase==Phase::Fault || session.phase==Phase::Done) return 409;
  if(action=="volume") {
    int v=number("value",0,30);
    if(v<0) return 400;
    audio::volume(v-audio::currentVolume());
    return 200;
  }
  if(action=="confirm" && session.phase==Phase::Confirm && number("index",0,5)==int(session.index)) {
    advance(Key::Press);
    return 200;
  }
  if(session.phase!=Phase::Idle) return 409;
  if(action=="stop") { audio::stop(); return 200; }
  if(audio::track()) return 409;
  if(action=="start") {
    if(number("index",0,5)!=int(session.index)) return 409;
    advance(Key::Hold);
  } else if(action=="select") {
    int i=number("value",0,5);
    if(i<0) return 400;
    session.index=i;
    logEvent(session.stage().name);
  } else if(action=="save" || action=="reset") return configure(action=="reset");
  else if(action=="test") {
    int n=number("value",1,13);
    if(n<0) return 400;
    audio::play(n);
    logEvent("Uji audio");
  } else if(action=="led") screen::test();
  else if(action=="sync") {
    auto stamp=number("value",946684800,2147483647);
    if(stamp<0) return 400;
    screen::sync(stamp);
    logEvent("Jam disinkronkan");
  } else return 400;
  return 200;
}

// Server menunggu loop utama untuk membaca status atau mengubah perangkat.
// Klien lambat tidak menahan polling tombol, animasi, atau timer.
static void request() {
  xSemaphoreGive(pending);
  xSemaphoreTake(completed,portMAX_DELAY);
  web.sendHeader("Cache-Control","no-store");
  web.send(code,"application/json",response);
}

static void serve(void *) {
  for(;;) {
    if(dnsReady) dns.processNextRequest();
    web.handleClient();
    delay(2);
  }
}

static size_t ssidLength(const wifi_ap_config_t &ap) {
  return ap.ssid_len ? ap.ssid_len :
    strnlen(reinterpret_cast<const char*>(ap.ssid),sizeof ap.ssid);
}

// Uji radio dari USB tanpa mengubah NVS atau memulai ulang sesi.
static int8_t originalPower;
static void radioPower(int8_t power) {
  const auto result=esp_wifi_set_max_tx_power(power);
  if(result!=ESP_OK) Serial.printf("[WiFi] TX gagal: %s\n",esp_err_to_name(result));
}

static bool startAP() {
  if(!WiFi.mode(WIFI_AP)) { apStatus="WiFi.mode gagal"; return false; }
  if(!WiFi.softAP(settings.ssid,settings.password,6,0,4)) {
    apStatus="softAP gagal"; return false;
  }
  if(!(WiFi.waitStatusBits(AP_STARTED_BIT,1500) & AP_STARTED_BIT)) {
    apStatus="Tidak ada AP_START"; return false;
  }
  wifi_config_t config{};
  if(esp_wifi_get_config(WIFI_IF_AP,&config)!=ESP_OK || config.ap.ssid_hidden ||
     ssidLength(config.ap)!=strlen(settings.ssid) ||
     memcmp(config.ap.ssid,settings.ssid,strlen(settings.ssid))!=0) {
    apStatus="Konfigurasi radio tidak cocok"; return false;
  }
  if(WiFi.softAPIP()!=IPAddress(192,168,4,1)) {
    apStatus="IP AP tidak sesuai"; return false;
  }
  if(esp_wifi_get_max_tx_power(&originalPower)==ESP_OK)
    radioPower(WIFI_POWER_8_5dBm);
  apStatus="AP_START";
  return true;
}

static void printWiFi() {
  Serial.printf("[WiFi] %s | DNS=%d HTTP-task=%d\n",apStatus,dnsReady,ready);
  if(!(WiFi.getStatusBits() & AP_STARTED_BIT)) {
    Serial.println("[WiFi] AP tidak aktif");
    return;
  }
  wifi_config_t config{};
  int8_t power=0;
  if(esp_wifi_get_max_tx_power(&power)==ESP_OK)
    Serial.printf("[WiFi] Batas TX %.2f dBm | bawaan %.2f dBm\n",power/4.0,originalPower/4.0);
  if(esp_wifi_get_config(WIFI_IF_AP,&config)==ESP_OK)
    Serial.printf("[WiFi] SSID=%.*s hidden=%u channel=%u IP=%s klien=%u\n",
      int(ssidLength(config.ap)),reinterpret_cast<const char*>(config.ap.ssid),
      config.ap.ssid_hidden,config.ap.channel,WiFi.softAPIP().toString().c_str(),
      WiFi.softAPgetStationNum());
}

bool portalReady() { return ready && dnsReady; }

void portalBegin() {
  rtcOK=session.phase!=Phase::Fault || strcmp(error,"ERROR RTC")!=0;
  audioOK=session.phase!=Phase::Fault;
  liveSsid=settings.ssid;
  WiFi.persistent(false);
  for(int attempt=1;attempt<=3;attempt++) {
    if(startAP()) break;
    logEvent(apStatus);
    WiFi.mode(WIFI_OFF);
    if(attempt==3) return;
    delay(300);
  }
  dnsReady=dns.start(53,"*",WiFi.softAPIP());
  if(!dnsReady) logEvent("DNS gagal, akses lewat IP");
  pending=xSemaphoreCreateBinary();
  completed=xSemaphoreCreateBinary();
  if(!pending || !completed) { logEvent("Memori portal tidak cukup"); return; }
  const char *headers[]={"X-SIPORA","X-Admin","X-Offset"};
  web.collectHeaders(headers,3);
  web.on("/",HTTP_GET,[](){
    if(web.hostHeader()!="192.168.4.1" && web.hostHeader()!="192.168.4.1:80") {
      web.sendHeader("Location","http://192.168.4.1/");
      web.send(302); return;
    }
    web.sendHeader("X-Frame-Options","DENY");
    web.sendHeader("Cache-Control","no-store");
    web.send_P(200,"text/html; charset=utf-8",page);
  });
  web.on("/status",HTTP_GET,request);
  auto post=[](){
    if(web.header("X-SIPORA")!="1" || (web.hostHeader()!="192.168.4.1" && web.hostHeader()!="192.168.4.1:80")) {
      web.send(403); return;
    }
    request();
  };
  for(const char *path:{"/control","/ota/login","/ota/logout","/ota/chunk","/ota/finish","/ota/calibrate"})
    web.on(path,HTTP_POST,post);
  web.onNotFound([](){
    web.sendHeader("Location","http://192.168.4.1/");
    web.send(302);
  });
  web.begin();
  ready=xTaskCreate(serve,"portal",8192,nullptr,1,nullptr)==pdPASS;
  if(!ready) logEvent("Portal gagal");
  printWiFi();
}

void portalLoop() {
  if(Serial.available()) {
    const int ch=Serial.read();
    if(ch=='r') Serial.printf("[Boot] Reset %s | CPU %u MHz\n",resetReason(),getCpuFrequencyMhz());
    if(ch=='b') Serial.printf("[Baterai] v%s GPIO%u %d mV level=%d%% rendah=%d\n",
      SIPORA_VERSION,cfg::batteryPin,battery::millivolts(),battery::percent(),battery::low());
    if(ch=='t') Serial.printf("[SIPORA] fase=%d tahap=%u sisa=%lu trek=%d volume=%d GPIO0=%d GPIO1=%d NEXT=%d\n",
      int(session.phase),session.index+1,session.phase==Phase::Running ? (unsigned long)session.remaining(millis()) : 0UL,
      audio::track(),audio::currentVolume(),digitalRead(cfg::up),digitalRead(cfg::down),digitalRead(cfg::next));
    if(originalPower && session.phase==Phase::Idle && (ch=='l' || ch=='m' || ch=='h')) {
      radioPower(ch=='l' ? WIFI_POWER_8_5dBm : ch=='m' ? WIFI_POWER_13dBm : originalPower);
      printWiFi();
    }
    if(ch=='?' || ch=='w') printWiFi();
    if(ch=='?') Serial.printf("Konfigurasi tersimpan: %s / %s\n",settings.ssid,settings.password);
  }
  if(!ready) return;
  static int clients=0;
  static uint32_t checked=0;
  if(millis()-checked>=1000) {
    checked=millis();
    int n=WiFi.softAPgetStationNum();
    if(n!=clients) logEvent(n>clients ? "Klien terhubung" : "Klien terputus");
    clients=n;
  }
  if(xSemaphoreTake(pending,0)==pdTRUE) {
    if(web.uri().startsWith("/ota/")) code=ota::handle(web,response);
    else {
      code=web.method()==HTTP_POST ? command() : 200;
      status();
    }
    xSemaphoreGive(completed);
  }
}
