#pragma once
// Sends the 50 Hz samples to the health server over WiFi. The 50 Hz loop (core 1) only fills batches; a task on
// core 0 uploads them, so a slow network never delays sampling.
#include <Arduino.h>
#include <HTTPClient.h>
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <sys/time.h>
#include "cloud_batch.h"
#include "cloud_roots.h"
#include "secrets.h"

// ponytail: about 2 min of samples are kept in RAM while offline, then the oldest are dropped; use flash for more
#define CLOUD_QUEUE 24
static QueueHandle_t cloud_queue = nullptr;

static int64_t cloud_now_ms() {
  struct timeval tv;
  gettimeofday(&tv, nullptr);
  return (int64_t)tv.tv_sec * 1000 + tv.tv_usec / 1000;
}

static volatile int wifi_reason = 0;

static bool wifi_join(const char* ssid, const char* pass) {
  WiFi.disconnect();
  delay(500);
  wifi_reason = 0;
  WiFi.begin(ssid, pass);
  WiFi.setTxPower(WIFI_POWER_8_5dBm);   // measured on the arm board: 0 of 8 joins at the default 19.5 dBm, 8 of 8 at 8.5
  for (int i = 0; i < 40 && WiFi.status() != WL_CONNECTED; i++) delay(500);
  if (WiFi.status() == WL_CONNECTED) return true;
  // 201: network not found, 15 or 204: usually a wrong password, others: esp_wifi_types.h, wifi_err_reason_t
  Serial.printf("[CLOUD] Khong vao duoc WiFi \"%s\", ma ly do %d (%s)\n", ssid, wifi_reason,
                WiFi.disconnectReasonName((wifi_err_reason_t)wifi_reason));
  if (wifi_reason == WIFI_REASON_NO_AP_FOUND) {      // show what is there: often a different name or a 5 GHz network
    WiFi.disconnect();
    delay(200);
    const int found = WiFi.scanNetworks();
    Serial.printf("[CLOUD] Quet thay %d mang 2.4 GHz\n", found);
    for (int i = 0; i < found; i++)
      Serial.printf("[CLOUD]   \"%s\" kenh %d, %d dBm\n", WiFi.SSID(i).c_str(), WiFi.channel(i), WiFi.RSSI(i));
    WiFi.scanDelete();
  }
  return false;
}

static void cloud_task(void*) {
  static CloudBatch b;
  static char body[CLOUD_BODY_MAX];
  static WiFiClientSecure tls;
  static HTTPClient http;
  WiFi.mode(WIFI_STA);
  WiFi.onEvent([](WiFiEvent_t, WiFiEventInfo_t info) { wifi_reason = info.wifi_sta_disconnected.reason; },
               ARDUINO_EVENT_WIFI_STA_DISCONNECTED);
  configTime(0, 0, "pool.ntp.org", "time.google.com");
  tls.setCACert(CLOUD_ROOTS);
  http.setReuse(true);
  http.setTimeout(20000);
  bool have = false, online = false;
  for (;;) {
    if (WiFi.status() != WL_CONNECTED) {
      online = false;
      if (!wifi_join(WIFI_SSID, WIFI_PASS) && !(strlen(WIFI_SSID2) && wifi_join(WIFI_SSID2, WIFI_PASS2))) continue;
    }
    if (!online) {
      online = true;
      Serial.printf("[CLOUD] WiFi OK: %s (%d dBm)\n", WiFi.SSID().c_str(), WiFi.RSSI());
    }
    if (!have && xQueueReceive(cloud_queue, &b, pdMS_TO_TICKS(5000)) != pdTRUE) {
      if (time(nullptr) < 1700000000) Serial.println("[CLOUD] Dang cho gio tu Internet (NTP)...");
      continue;
    }
    have = true;
    const size_t size = cloud_body(b, body);
    int code = -1;
    if (http.begin(tls, CLOUD_URL)) {
      http.addHeader("Content-Type", "application/json");
      http.addHeader("X-Device-Key", DEVICE_KEY);
      code = http.POST((uint8_t*)body, size);
      if (code > 0) http.getString();     // read to the end so the connection can be reused
      http.end();
    }
    Serial.printf("[CLOUD] gui %u mau -> %d%s | cho %u goi | RAM %u\n", b.n, code,
                  code == 200 ? " OK" : code == 401 ? " SAI DEVICE_KEY" : " LOI", (unsigned)uxQueueMessagesWaiting(cloud_queue),
                  (unsigned)ESP.getFreeHeap());
    if (code == 200 || code == 400) have = false;    // 400: too old or malformed, sending it again cannot help
    else delay(3000);                                // server waking up or unreachable: try the same batch again
  }
}

static void cloud_begin() {
  cloud_queue = xQueueCreate(CLOUD_QUEUE, sizeof(CloudBatch));
  if (!cloud_queue || xTaskCreatePinnedToCore(cloud_task, "cloud", 12288, nullptr, 1, nullptr, 0) != pdPASS)
    Serial.println("[CLOUD] Khong du RAM, chi chay Bluetooth");
}

// Call once per 50 Hz sample. `fall` is true only for the sample at which a fall was confirmed.
static void cloud_add(const int16_t* v, const char* activity, bool fall) {
  static CloudBatch b;
  static uint32_t started = 0;
  if (!cloud_queue) return;
  const uint32_t now = millis();
  if (b.n && (b.n == CLOUD_N || abs((int32_t)(now - started - b.n * 20)) > 60)) {     // full, or samples were lost
    if (xQueueSend(cloud_queue, &b, 0) != pdTRUE) {
      static CloudBatch oldest;
      xQueueReceive(cloud_queue, &oldest, 0);
      xQueueSend(cloud_queue, &b, 0);
    }
    b.n = 0;
  }
  if (b.n == 0) {
    b.t0_ms = cloud_now_ms();
    if (b.t0_ms < 1700000000000LL) return;           // the clock is not set yet
    started = now;
  }
  const int second = b.n / 50;
  if (b.n % 50 == 0) {
    b.activity[second] = activity;
    b.fall[second] = 0;
  }
  b.fall[second] |= fall;
  memcpy(b.v[b.n++], v, sizeof(b.v[0]));
}
