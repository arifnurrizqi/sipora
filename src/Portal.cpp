#include <Arduino.h>
#include <WiFi.h>
#include <WebServer.h>
#include <DNSServer.h>
#include <RTClib.h>
#include <cJSON.h>
#include "Portal.h"
#include "Devices.h"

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
static bool networkChanged;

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
  num("brightness",settings.brightness); num("speed",settings.speed);
  num("hold",settings.hold); num("defaultVolume",settings.volume);
  num("heap",ESP.getFreeHeap()); num("uptime",millis()/1000);
  num("clients",WiFi.softAPgetStationNum());
  num("buttons",(!digitalRead(cfg::up)) | ((!digitalRead(cfg::down))<<1) | ((!digitalRead(cfg::next))<<2));
  num("audio",audioOK && session.phase!=Phase::Fault);
  num("clock",rtcOK ? screen::clockTime() : 0);
  cJSON_AddStringToObject(j,"rtcInfo",screen::rtcDiagnostic());
  num("restart",networkChanged);
  cJSON_AddStringToObject(j,"ssid",settings.ssid);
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

static bool printable(const String &s,size_t min,size_t max) {
  if(s.length()<min || s.length()>max) return false;
  for(unsigned i=0;i<s.length();i++) if(s[i]<32 || s[i]>126) return false;
  return true;
}

static int configure(bool reset) {
  Settings next=reset ? Settings{} : settings;
  if(reset) {
    strcpy(next.password,settings.password);
  } else {
    for(int i=0;i<6;i++) {
      next.duration[i]=number("d"+String(i),2,5999);
      next.warning[i]=number("w"+String(i),1,5998);
    }
    next.brightness=number("brightness",0,15);
    next.speed=number("speed",15,100);
    next.volume=number("defaultVolume",0,30);
    next.hold=number("hold",1000,5000);
    String ssid=web.arg("ssid"), password=web.arg("password");
    ssid.trim();
    if(!printable(ssid,1,32)) return 400;
    ssid.toCharArray(next.ssid,sizeof next.ssid);
    if(password.length()) {
      if(!printable(password,8,63)) return 400;
      password.toCharArray(next.password,sizeof next.password);
    }
  }
  if(!next.valid()) return 400;
  bool changed=strcmp(next.password,settings.password)!=0;
  if(!saveSettings(next)) return 500;
  networkChanged=networkChanged || changed || liveSsid!=settings.ssid;
  screen::apply();
  audio::volume(settings.volume-audio::currentVolume());
  logEvent(reset ? "Pengaturan awal dipulihkan" : "Konfigurasi disimpan");
  return 200;
}

static int command() {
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
    dns.processNextRequest();
    web.handleClient();
    delay(2);
  }
}

void portalBegin() {
  rtcOK=session.phase!=Phase::Fault || strcmp(error,"ERROR RTC")!=0;
  audioOK=session.phase!=Phase::Fault;
  liveSsid=settings.ssid;
  WiFi.mode(WIFI_AP);
  if(!WiFi.softAP(settings.ssid,settings.password)) { logEvent("Hotspot gagal"); return; }
  dns.start(53,"*",WiFi.softAPIP());
  pending=xSemaphoreCreateBinary();
  completed=xSemaphoreCreateBinary();
  if(!pending || !completed) return;
  const char *headers[]={"X-SIPORA"};
  web.collectHeaders(headers,1);
  web.on("/",HTTP_GET,[](){
    if(web.hostHeader()!="192.168.4.1" && web.hostHeader()!="192.168.4.1:80") {
      web.sendHeader("Location","http://192.168.4.1/");
      web.send(302); return;
    }
    web.sendHeader("X-Frame-Options","DENY");
    web.send_P(200,"text/html; charset=utf-8",page);
  });
  web.on("/status",HTTP_GET,request);
  web.on("/control",HTTP_POST,[](){
    if(web.header("X-SIPORA")!="1" || (web.hostHeader()!="192.168.4.1" && web.hostHeader()!="192.168.4.1:80")) {
      web.send(403); return;
    }
    request();
  });
  web.onNotFound([](){
    web.sendHeader("Location","http://192.168.4.1/");
    web.send(302);
  });
  web.begin();
  ready=xTaskCreate(serve,"portal",8192,nullptr,1,nullptr)==pdPASS;
  if(!ready) logEvent("Portal gagal");
}

void portalLoop() {
  if(Serial.available() && Serial.read()=='?')
    Serial.printf("WiFi %s / %s  http://192.168.4.1/\n",settings.ssid,settings.password);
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
    code=web.method()==HTTP_POST ? command() : 200;
    status();
    xSemaphoreGive(completed);
  }
}
