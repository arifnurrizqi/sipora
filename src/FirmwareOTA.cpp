#include "FirmwareOTA.h"
#include "OtaPublicKey.h"
#include "Devices.h"
#include "Battery.h"
#include "Portal.h"
#include <esp_ota_ops.h>
#include <mbedtls/base64.h>
#include <mbedtls/sha256.h>
#include <mbedtls/pk.h>

// Tunda konfirmasi otomatis Arduino hingga perangkat dan portal siap.
extern "C" bool verifyRollbackLater() { return true; }

namespace ota {
void verifyBoot(bool ready) {
  esp_ota_img_states_t state;
  if(esp_ota_get_state_partition(esp_ota_get_running_partition(),&state)!=ESP_OK ||
     state!=ESP_OTA_IMG_PENDING_VERIFY) return;
  if(ready) {
    if(esp_ota_mark_app_valid_cancel_rollback()!=ESP_OK) logEvent("Konfirmasi OTA gagal");
  } else {
    logEvent("Boot OTA gagal, mencoba kembali ke versi lama");
    esp_ota_mark_app_invalid_rollback_and_reboot();
  }
}
// Semua fungsi dipanggil dari loop utama, termasuk penulisan flash.
static String token;
static uint32_t activity, failedAt, restartAt, expected, received;
static uint8_t failures;
static bool writing, reboot;
static esp_ota_handle_t handleId;
static const esp_partition_t *slot;
static mbedtls_sha256_context sha;
static uint8_t signature[72], block[4096];
static size_t sigLen;
static const uint8_t adminHash[] = {0xee,0xe3,0x52,0xb6,0xf1,0x6b,0xce,0x7b,0x80,0x88,0x7d,0x04,0x73,0xc3,0x56,0x7b,0xc5,0x8e,0x16,0x52,0x73,0x4e,0x7f,0xb1,0x6b,0x57,0x2d,0x99,0xd9,0xdc,0x1c,0x23};

uint32_t capacity() {
  const auto *part=esp_ota_get_next_update_partition(nullptr);
  return part ? part->size : 0;
}

bool locked() { return writing || reboot; }

static int abortUpload(int code) {
  if(writing) {
    esp_ota_abort(handleId);
    mbedtls_sha256_free(&sha);
    writing=false;
    screen::apply();
    logEvent("OTA dibatalkan");
  }
  return code;
}

void tick() {
  if(reboot && millis()-restartAt>=1800) ESP.restart();
  if(writing && millis()-activity>=30000) abortUpload(408);
  if(token.length() && millis()-activity>=300000) token="";
}

static int login(WebServer &web,String &response) {
  if(failures>=5 && millis()-failedAt<60000) return 429;
  const String pass=web.arg("plain");
  uint8_t digest[32];
  if(mbedtls_sha256_ret((const uint8_t*)pass.c_str(),pass.length(),digest,0)) return 500;
  uint8_t diff=0;
  for(size_t i=0;i<32;++i) diff|=digest[i]^adminHash[i];
  if(diff) {
    failedAt=millis();
    if(failures<5) ++failures;
    return 401;
  }
  failures=0;
  char nonce[49];
  uint8_t bytes[24];
  esp_fill_random(bytes,sizeof bytes);
  for(unsigned i=0;i<sizeof bytes;i++) snprintf(nonce+2*i,3,"%02x",bytes[i]);
  token=nonce;
  if(token.length()!=48) {token="";return 500;}
  activity=millis();
  response=String("{\"token\":\"")+token+"\"}";
  return 200;
}

static bool verifySignature() {
  uint8_t hash[32];
  if(mbedtls_sha256_finish_ret(&sha,hash)) return false;
  mbedtls_pk_context key;
  mbedtls_pk_init(&key);
  bool ok=mbedtls_pk_parse_public_key(&key,otaKey,sizeof otaKey)==0 &&
    mbedtls_pk_verify(&key,MBEDTLS_MD_SHA256,hash,sizeof hash,signature,sigLen)==0;
  mbedtls_pk_free(&key);
  return ok;
}

static int finish() {
  if(!writing || received!=expected || !verifySignature()) return abortUpload(422);
  mbedtls_sha256_free(&sha);
  writing=false;
  if(esp_ota_end(handleId)!=ESP_OK || esp_ota_set_boot_partition(slot)!=ESP_OK) {
    screen::apply();
    return 422;
  }
  reboot=true;
  restartAt=millis();
  token="";
  screen::progress(100);
  logEvent("OTA terverifikasi, restart");
  return 200;
}

int handle(WebServer &web,String &response) {
  response="{}";
  const String route=web.uri();
  if(reboot || session.phase!=Phase::Idle || audio::track()) return 409;
  if(route=="/ota/login") return writing ? 409 : login(web,response);
  if(!token.length() || token!=web.header("X-Admin")) return 401;
  if(route=="/ota/calibrate") {
    if(writing) return 409;
    const String ref=web.arg("plain");
    if(ref!="reset" && (ref.length()!=4 || String(ref.toInt())!=ref)) return 400;
    if(!battery::calibrate(ref=="reset" ? 0 : ref.toInt())) return 400;
    activity=millis();
    return 200;
  }
  if(route=="/ota/logout") {token="";return abortUpload(200);}
  if(route=="/ota/finish") return finish();
  if(route!="/ota/chunk") return 404;
  if(web.header("X-Offset")!=String(writing ? received+96 : 0)) return abortUpload(409);
  const String body=web.arg("plain");
  size_t size=0;
  if(!body.length() || body.length()>5464 ||
     mbedtls_base64_decode(block,sizeof block,&size,(const uint8_t*)body.c_str(),body.length()) || !size)
    return abortUpload(400);
  uint8_t *data=block;
  if(!writing) {
    if(size<112 || memcmp(block,"SIPORA-C3-V1",12) || block[96]!=0xe9 ||
       block[108]!=5 || block[109]!=0) return 422;
    memcpy(&expected,block+12,4);
    sigLen=block[16];
    slot=esp_ota_get_next_update_partition(nullptr);
    if(!slot || expected<1024 || expected>slot->size || !sigLen || sigLen>sizeof signature) return 422;
    memcpy(signature,block+17,sigLen);
    size-=96;
    data+=96;
    received=0;
    if(esp_ota_begin(slot,OTA_WITH_SEQUENTIAL_WRITES,&handleId)!=ESP_OK) return 500;
    writing=true;
    mbedtls_sha256_init(&sha);
    if(mbedtls_sha256_starts_ret(&sha,0)) return abortUpload(500);
    logEvent("OTA dimulai");
  }
  if(size>expected-received) return abortUpload(422);
  if(esp_ota_write(handleId,data,size)!=ESP_OK || mbedtls_sha256_update_ret(&sha,data,size))
    return abortUpload(500);
  received+=size;
  activity=millis();
  screen::progress(received*99/expected);
  return 200;
}
}
