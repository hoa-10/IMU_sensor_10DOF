#pragma once
// One 5 s batch of samples and its JSON body for POST /ingest (health-harness, apps/live/server.py).
// No Arduino code here, so it can be compiled and checked on a PC.
#include <stdint.h>
#include <stdio.h>

#define CLOUD_N 250          // samples per batch (50 Hz x 5 s)
#ifdef ENABLE_ADL_CLASSIFIER // the waist board sends acceleration, activity and falls; the arm board sends the pulse
#define CLOUD_CH 3
#else
#define CLOUD_CH 1
#endif

struct CloudBatch {
  int64_t t0_ms;             // Unix time of the first sample
  uint16_t n;
  int16_t v[CLOUD_N][CLOUD_CH];   // acceleration in mg, or pulse in mV
  const char* activity[CLOUD_N / 50];   // one label and one fall flag per second
  uint8_t fall[CLOUD_N / 50];
};

static const size_t CLOUD_BODY_MAX = CLOUD_N * (CLOUD_CH * 8 + 3) + 256;

static size_t cloud_body(const CloudBatch& b, char* out) {
  char* p = out;
#ifdef ENABLE_ADL_CLASSIFIER
  p += sprintf(p, "{\"board\":\"imu\",\"t0_ms\":%lld,\"activity\":[", (long long)b.t0_ms);
  const int seconds = (b.n + 49) / 50;
  for (int i = 0; i < seconds; i++) p += sprintf(p, "%s\"%s\"", i ? "," : "", b.activity[i]);
  p += sprintf(p, "],\"fall\":[");
  for (int i = 0; i < seconds; i++) p += sprintf(p, "%s%d", i ? "," : "", b.fall[i]);
  p += sprintf(p, "],\"acc\":[");
  for (int i = 0; i < b.n; i++)
    p += sprintf(p, "%s[%.3f,%.3f,%.3f]", i ? "," : "", b.v[i][0] / 1000.0, b.v[i][1] / 1000.0, b.v[i][2] / 1000.0);
#else
  p += sprintf(p, "{\"board\":\"ppg\",\"t0_ms\":%lld,\"pulse\":[", (long long)b.t0_ms);
  for (int i = 0; i < b.n; i++) p += sprintf(p, "%s%d", i ? "," : "", b.v[i][0]);
#endif
  p += sprintf(p, "]}");
  return p - out;
}
