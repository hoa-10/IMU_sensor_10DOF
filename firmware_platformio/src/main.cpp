#include <Arduino.h>
#include <Wire.h>
#include <NimBLEDevice.h>
#include "esp32_fall_ai_model.h"
#ifdef ENABLE_ADL_CLASSIFIER
#include "esp32_adl_cheb_rc.h"
#endif
#if __has_include("secrets.h")   // WiFi upload; see secrets.example.h
#include "cloud.h"
#define ENABLE_CLOUD 1
#endif

#ifndef BLE_NAME
#define BLE_NAME "ESP32_IMU"
#endif
#define SDA_PIN 3
#define SCL_PIN 4

#define ADXL345_ADDR 0x53
#define GYRO_ADDR    0x68
#define QMC_MAG_ADDR 0x0C

// Pulse Sensor (analog, PPG quang hoc) - chan ADC1 con trong, khong dung chung voi I2C
#define PULSE_PIN 5

#define SERVICE_UUID         "19b10000-e8f2-537e-4f6c-d104768a1214"
#define CHARACTERISTIC_UUID  "19b10002-e8f2-537e-4f6c-d104768a1214"
#define CHAR_FALL_ALERT_UUID "19b10003-e8f2-537e-4f6c-d104768a1214"
#define CHAR_ACTIVITY_UUID   "19b10004-e8f2-537e-4f6c-d104768a1214"

NimBLEServer* pServer = nullptr;
NimBLECharacteristic* pCharacteristic = nullptr;
NimBLECharacteristic* pFallAlertChar = nullptr;
#ifdef ENABLE_ADL_CLASSIFIER
NimBLECharacteristic* pActivityChar = nullptr;
#endif
bool deviceConnected = false;

// 12 x int16 Little-Endian = 24 bytes (goi tin stream lien tuc 50Hz)
// [0-2] Accel g*1000 | [3-5] Gyro dps*10 | [6-8] Mag uT*10
// [9] Pulse raw ADC (0-4095) | [10] Quick BPM (uoc tinh nhanh de xem live,
// khong phai so chinh thuc - nhip tim chuan se duoc xu ly o ngoai, VD qua LLM)
// [11] IBI ms (khoang cach nhip gan nhat, tinh nhanh on-device)
int16_t packet[12] = {0};

float ax = 0.0f, ay = 0.0f, az = 0.0f;
bool accOk = false;   // the last accelerometer read succeeded
float gx = 0.0f, gy = 0.0f, gz = 0.0f;
float mx = 0.0f, my = 0.0f, mz = 0.0f;

float gx_offset = 0.0f, gy_offset = 0.0f, gz_offset = 0.0f;

// ===================== PULSE SENSOR (Quick Live Estimate) =====================
// Thuat toan bat dinh nguong dong (adaptive threshold), gion, chi de hien thi
// realtime cho nguoi dung biet dang do duoc nhip hay khong. Du lieu thô
// (pulse_raw) van duoc gui kem trong goi BLE de xu ly nhip tim chuan o ngoai.
int pulse_filter_buf[4] = {2000, 2000, 2000, 2000};
int pulse_filter_idx = 0;

float pulse_dc_baseline = 2000.0f;
float pulse_ac_signal = 0.0f;
float pulse_peak_amp = 15.0f;
float pulse_dyn_thresh = 5.0f;

volatile int pulseQuickBPM = 0;
volatile int pulseIBI = 750;
unsigned long pulseLastBeatTime = 0;
bool pulseDetected = false;
int pulse_rate_history[8] = {750, 750, 750, 750, 750, 750, 750, 750};
int pulse_rate_idx = 0;
int pulseRawLatest = 0;

class ServerCallbacks: public NimBLEServerCallbacks {
    void onConnect(NimBLEServer* pServer, ble_gap_conn_desc* desc) {
        deviceConnected = true;
        Serial.println("[BLE] Client Connected!");
        // Thiet lap thong so ket noi toi uu cho iOS / BLE:
        // 16 * 1.25ms = 20ms interval (chuan 50Hz), timeout = 400 * 10ms = 4000ms (tranh ngat dot ngot)
        pServer->updateConnParams(desc->conn_handle, 16, 20, 0, 400);
    };
    void onDisconnect(NimBLEServer* pServer) {
        deviceConnected = false;
        Serial.println("[BLE] Client Disconnected, restarting advertising...");
        NimBLEDevice::startAdvertising();
    }
};

void writeReg(uint8_t addr, uint8_t reg, uint8_t val) {
  Wire.beginTransmission(addr);
  Wire.write(reg);
  Wire.write(val);
  Wire.endTransmission(true);
}

void initSensors() {
  Serial.println("[INIT] Khoi tao module 10DOF tren GPIO 3 (SDA) & GPIO 4 (SCL)...");

  // 1. ADXL345 (Gia toc)
  Wire.beginTransmission(ADXL345_ADDR);
  if (Wire.endTransmission(true) == 0) {
    writeReg(ADXL345_ADDR, 0x2D, 0x08);
    writeReg(ADXL345_ADDR, 0x31, 0x08);
    Serial.println("  [+] ADXL345 OK (0x53)");
  }

  // 2. Gyroscope ITG3200
  Wire.beginTransmission(GYRO_ADDR);
  if (Wire.endTransmission(true) == 0) {
    writeReg(GYRO_ADDR, 0x6B, 0x00);
    writeReg(GYRO_ADDR, 0x3E, 0x00);
    writeReg(GYRO_ADDR, 0x16, 0x18);
    writeReg(GYRO_ADDR, 0x6A, 0x00);
    writeReg(GYRO_ADDR, 0x37, 0x02);
    Serial.println("  [+] ITG3200 OK (0x68)");
  }

  // 3. QMC5883L (Tu ke)
  Wire.beginTransmission(QMC_MAG_ADDR);
  if (Wire.endTransmission(true) == 0) {
    writeReg(QMC_MAG_ADDR, 0x0B, 0x01);
    writeReg(QMC_MAG_ADDR, 0x09, 0x1D);
    Serial.println("  [+] QMC5883L OK (0x0C)");
  }

  // 4. Pulse Sensor (analog PPG)
  // - Dung ADC_6db (thay vi 11db) de dai do vua khop hon voi muc tin hieu
  //   thuc te (~1.5V), giam do phan giai mV/ma bi lang phi.
  // - Dung analogReadMilliVolts() (co hieu chinh eFuse) thay vi analogRead()
  //   tho, giam meo phi tuyen cua SAR-ADC ESP32 da ghi nhan tren forum.
  Serial.println("[INIT] Khoi tao Pulse Sensor tren GPIO 5 (ADC, 11dB, calibrated mV)...");
  analogReadResolution(12);
  analogSetPinAttenuation(PULSE_PIN, ADC_11db);   // 6 dB clips at ~1.75 V; the sensor idles at ~Vcc/2 = 1.65 V

  long sum = 0;
  for (int i = 0; i < 50; i++) {
    sum += analogReadMilliVolts(PULSE_PIN);
    delay(5);
  }
  pulse_dc_baseline = (float)sum / 50.0f;
  for (int i = 0; i < 4; i++) pulse_filter_buf[i] = (int)pulse_dc_baseline;
  pulseLastBeatTime = millis();
  Serial.println("  [+] Pulse Sensor OK (GPIO 5)");
}

void readSensors() {
  accOk = false;
  // 1. Gia toc ADXL345
  Wire.beginTransmission(ADXL345_ADDR);
  Wire.write(0x32);
  if (Wire.endTransmission(true) == 0) {
    if (Wire.requestFrom((int)ADXL345_ADDR, 6) == 6) {
      int16_t rx = Wire.read() | (Wire.read() << 8);
      int16_t ry = Wire.read() | (Wire.read() << 8);
      int16_t rz = Wire.read() | (Wire.read() << 8);
      ax = (float)rx * 0.0039f;
      ay = (float)ry * 0.0039f;
      az = (float)rz * 0.0039f;
      accOk = true;
    }
  }

  // 2. Con quay Gyro ITG3200
  Wire.beginTransmission(GYRO_ADDR);
  Wire.write(0x1D);
  if (Wire.endTransmission(true) == 0) {
    if (Wire.requestFrom((int)GYRO_ADDR, 6) == 6) {
      int16_t rx = (Wire.read() << 8) | Wire.read();
      int16_t ry = (Wire.read() << 8) | Wire.read();
      int16_t rz = (Wire.read() << 8) | Wire.read();
      gx = ((float)rx / 14.375f) - gx_offset;
      gy = ((float)ry / 14.375f) - gy_offset;
      gz = ((float)rz / 14.375f) - gz_offset;
    }
  }

  // 3. Tu ke QMC5883L
  Wire.beginTransmission(QMC_MAG_ADDR);
  Wire.write(0x0A);
  Wire.write(0x01);
  Wire.endTransmission(true);

  Wire.beginTransmission(QMC_MAG_ADDR);
  Wire.write(0x00);
  if (Wire.endTransmission(true) == 0) {
    if (Wire.requestFrom((int)QMC_MAG_ADDR, 6) == 6) {
      int16_t rx = Wire.read() | (Wire.read() << 8);
      int16_t ry = Wire.read() | (Wire.read() << 8);
      int16_t rz = Wire.read() | (Wire.read() << 8);
      mx = (float)rx / 30.0f;
      my = (float)ry / 30.0f;
      mz = (float)rz / 30.0f;
    }
  }
}

// Doc ADC nhieu lan lien tiep roi lay trung binh (oversampling) de giam
// nhieu ngau nhien cua SAR-ADC ESP32. Dung analogReadMilliVolts() (co hieu
// chinh eFuse rieng cho tung chip) thay vi analogRead() tho de giam meo
// phi tuyen - ca hai la khuyen nghi tu forum ESP32 cho tin hieu bien do nho.
int readPulseOversampled(int n) {
  long sum = 0;
  for (int i = 0; i < n; i++) {
    sum += analogReadMilliVolts(PULSE_PIN);
  }
  return (int)(sum / n);
}

// Doc + xu ly nhanh 1 mau Pulse Sensor: loc trung binh dong, tach baseline DC,
// bat dinh bang nguong dong (adaptive threshold) -> chi phuc vu hien thi live.
void readPulseQuick() {
  // Giam oversampling tu 64 xuong 8 mau: tiet kiem ~11ms CPU moi chu ky 20ms,
  // giup CPU khong bi qua tai va NimBLE BLE stack khong bi drop goi / mat ket noi.
  int raw = readPulseOversampled(8);
  pulseRawLatest = raw;

  // 1. Loc trung binh dong 4 mau
  pulse_filter_buf[pulse_filter_idx] = raw;
  pulse_filter_idx = (pulse_filter_idx + 1) % 4;
  float smoothed = (pulse_filter_buf[0] + pulse_filter_buf[1] + pulse_filter_buf[2] + pulse_filter_buf[3]) / 4.0f;

  // 2. Tach baseline DC troi cham
  pulse_dc_baseline += 0.015f * (smoothed - pulse_dc_baseline);

  // 3. Tin hieu song xung AC
  pulse_ac_signal = smoothed - pulse_dc_baseline;

  unsigned long now = millis();
  unsigned long timeSinceLast = now - pulseLastBeatTime;

  // 4. Cap nhat nguong dong do nhay cao (Min threshold = 4.0)
  if (pulse_ac_signal > pulse_dyn_thresh) {
    if (pulse_ac_signal > pulse_peak_amp) {
      pulse_peak_amp = pulse_ac_signal;
    }
  } else {
    pulse_peak_amp *= 0.997f; // Suy hao nhe
    if (pulse_peak_amp < 8.0f) pulse_peak_amp = 8.0f;
  }
  pulse_dyn_thresh = pulse_peak_amp * 0.45f;
  if (pulse_dyn_thresh < 3.5f) pulse_dyn_thresh = 3.5f;

  // 5. Bat dinh nhip tim (300ms - 1500ms ~ 40-200 BPM)
  if (timeSinceLast > 320) {
    if ((pulse_ac_signal > pulse_dyn_thresh) && !pulseDetected && (timeSinceLast > (unsigned long)(pulseIBI * 0.55f))) {
      pulseDetected = true;
      pulseIBI = timeSinceLast;
      pulseLastBeatTime = now;

      pulse_rate_history[pulse_rate_idx] = pulseIBI;
      pulse_rate_idx = (pulse_rate_idx + 1) % 8;

      long sumIBI = 0;
      for (int i = 0; i < 8; i++) sumIBI += pulse_rate_history[i];
      int avgIBI = sumIBI / 8;

      if (avgIBI > 0) {
        int calcBPM = 60000 / avgIBI;
        if (calcBPM >= 45 && calcBPM <= 180) {
          pulseQuickBPM = calcBPM;
        }
      }
    }
  }

  if (pulse_ac_signal < (pulse_dyn_thresh * 0.2f) && pulseDetected) {
    pulseDetected = false;
  }

  if (timeSinceLast > 2500) {
    pulseQuickBPM = 0;
  }
}

// ===================== TINYML FALL DETECTOR STATE =====================
static float ai_acc_buf[AI_TOTAL_SAMPLES][3];
static float ai_gyr_buf[AI_TOTAL_SAMPLES][3];
static int ai_buf_head = 0;
static int ai_samples_recorded = 0;
static int ai_post_samples_left = 0;
static bool ai_is_capturing = false;
static bool ai_fall_alert_active = false;
static unsigned long ai_fall_alert_start_time = 0;
static float ai_last_prob = 0.0f;
static float ai_last_tilt_a = 0.0f;

#ifdef ENABLE_ADL_CLASSIFIER
// ===================== ON-CHIP EDGE CHEB-RC v3 ADL CLASSIFIER (CORE 0) =====================
static AdlClassifierState adl_state;
static float adl_ring_g[ADL_WIN][3];
static float adl_ring_b[ADL_WIN][3];
static float adl_ring_w[ADL_WIN][3];
static int   adl_ring_head = 0;
static int   adl_samples_total = 0;
static int   adl_since_last = 0;

// Double-buffered linear window handed off to Core 0 task (zero jitter on 50Hz Core 1 loop!)
static float adl_snap_g[ADL_WIN][3];
static float adl_snap_b[ADL_WIN][3];
static float adl_snap_w[ADL_WIN][3];
static volatile bool adl_busy = false;
static volatile int  adl_cur_cls = 5;   // standing
static volatile int  adl_cur_conf_pct = 0;
static TaskHandle_t  adl_task_handle = nullptr;

void adlInferenceTask(void* param) {
  (void)param;
  for (;;) {
    ulTaskNotifyTake(pdTRUE, portMAX_DELAY);
    unsigned long t0 = millis();
    int cls = adl_state.predict_window(adl_snap_g, adl_snap_b, adl_snap_w);
    int conf_pct = (int)(adl_state.last_conf * 100.0f + 0.5f);
    if (conf_pct > 100) conf_pct = 100;
    if (conf_pct < 0) conf_pct = 0;
    adl_cur_cls = cls;
    adl_cur_conf_pct = conf_pct;
    unsigned long dt = millis() - t0;

    if (deviceConnected && pActivityChar != nullptr) {
      char actBuf[36];
      snprintf(actBuf, sizeof(actBuf), "ACT:%s:%d%%", ADL_CLASS_NAMES[cls], conf_pct);
      pActivityChar->setValue((uint8_t*)actBuf, strlen(actBuf));
      pActivityChar->notify();
    }
    Serial.printf("[ADL AI] %s (%d%%) [raw:%s] (%lums)\n",
                  ADL_CLASS_NAMES[cls], conf_pct,
                  ADL_CLASS_NAMES[adl_state.last_raw_cls], dt);
    adl_busy = false;
  }
}
#endif

void setup() {
  Serial.begin(115200);
  Serial.setTxTimeoutMs(1); // khong cho log chan loop 50Hz. KHONG dung 0: HWCDC::write lap gan nhu vo han khi cam USB ma khong ai doc log
  delay(1000);
  Serial.println("\n[SYSTEM] Khoi dong ESP32-S3 9DOF + Pulse Sensor + TinyML AI Fall Detector...");

  // Tang toc I2C tu 100kHz len 400kHz (Fast Mode): giam thoi gian doc 3 cam bien tu 6ms xuong 1.5ms
  Wire.begin(SDA_PIN, SCL_PIN, 400000);
  Wire.setTimeOut(10);
  initSensors();

  NimBLEDevice::init(BLE_NAME);
  // Tang cong suat phat song Bluetooth len muc cuc dai (+9dBm) de xuyen vat can / co the nguoi tot hon, khong bi rot goi
  NimBLEDevice::setPower(ESP_PWR_LVL_P9);

  pServer = NimBLEDevice::createServer();
  pServer->setCallbacks(new ServerCallbacks());

  NimBLEService* pService = pServer->createService(SERVICE_UUID);
  pCharacteristic = pService->createCharacteristic(
      CHARACTERISTIC_UUID,
      NIMBLE_PROPERTY::READ | NIMBLE_PROPERTY::NOTIFY
  );
  pCharacteristic->setValue((uint8_t*)packet, sizeof(packet));

  // Dac tinh phat tin hieu bao dong nga tu AI tren ESP32:
  pFallAlertChar = pService->createCharacteristic(
      CHAR_FALL_ALERT_UUID,
      NIMBLE_PROPERTY::READ | NIMBLE_PROPERTY::NOTIFY
  );
  std::string idleMsg = "STATUS:OK";
  pFallAlertChar->setValue((uint8_t*)idleMsg.c_str(), idleMsg.length());

#ifdef ENABLE_ADL_CLASSIFIER
  pActivityChar = pService->createCharacteristic(
      CHAR_ACTIVITY_UUID,
      NIMBLE_PROPERTY::READ | NIMBLE_PROPERTY::NOTIFY
  );
  std::string initAct = "ACT:standing:0%";
  pActivityChar->setValue((uint8_t*)initAct.c_str(), initAct.length());
  adl_state.reset();
  xTaskCreatePinnedToCore(adlInferenceTask, "adl_cheb_rc", 8192, nullptr, 1, &adl_task_handle, 0);
  Serial.println("[AI] Edge Cheb-RC v3 ADL Classifier (50Hz + Causal EMA-Hyst): READY (Core 0)!");
#endif

  pService->start();

  NimBLEAdvertising* pAdvertising = NimBLEDevice::getAdvertising();
  pAdvertising->addServiceUUID(SERVICE_UUID);
  pAdvertising->setName(BLE_NAME);
  pAdvertising->setScanResponse(true);
  pAdvertising->start();

  Serial.println("[BLE] Dang phat song Bluetooth " BLE_NAME " - SAN SANG!");
  Serial.println("[AI] TinyML Fall Detector Model: READY (100% on-chip inference)!");
#ifdef ENABLE_CLOUD
  cloud_begin();
#endif
}

unsigned long lastTime = 0;
unsigned long lastPrint = 0;

void loop() {
  unsigned long now = millis();
  if (now - lastTime >= 20) { // 50 Hz
    lastTime = (now - lastTime < 100) ? lastTime + 20 : now;   // no drift: a late sample does not delay the next ones
    bool fallNow = false;

    readSensors();
    readPulseQuick();

    // 1. Luu vao Circular Ring Buffer cho TinyML AI (150 mau = 3.0s)
    ai_acc_buf[ai_buf_head][0] = ax;
    ai_acc_buf[ai_buf_head][1] = ay;
    ai_acc_buf[ai_buf_head][2] = az;
    ai_gyr_buf[ai_buf_head][0] = gx;
    ai_gyr_buf[ai_buf_head][1] = gy;
    ai_gyr_buf[ai_buf_head][2] = gz;
    ai_buf_head = (ai_buf_head + 1) % AI_TOTAL_SAMPLES;
    if (ai_samples_recorded < AI_TOTAL_SAMPLES) ai_samples_recorded++;

#ifdef ENABLE_ADL_CLASSIFIER
    // 1b. Luu vao Ring Buffer 50Hz (192 mau = 3.84s, stride 96 = 1.92s) cho Edge Cheb-RC v3
    float g_cur[3];
    adl_state.update_gravity(ax, ay, az, g_cur);
    adl_ring_g[adl_ring_head][0] = g_cur[0];
    adl_ring_g[adl_ring_head][1] = g_cur[1];
    adl_ring_g[adl_ring_head][2] = g_cur[2];
    adl_ring_b[adl_ring_head][0] = ax - g_cur[0];
    adl_ring_b[adl_ring_head][1] = ay - g_cur[1];
    adl_ring_b[adl_ring_head][2] = az - g_cur[2];
    adl_ring_w[adl_ring_head][0] = gx;
    adl_ring_w[adl_ring_head][1] = gy;
    adl_ring_w[adl_ring_head][2] = gz;
    adl_ring_head = (adl_ring_head + 1) % ADL_WIN;
    if (adl_samples_total < ADL_WIN) adl_samples_total++;
    adl_since_last++;
    if (adl_samples_total >= ADL_WIN && adl_since_last >= ADL_STRIDE && !adl_busy && adl_task_handle != nullptr) {
      adl_since_last = 0;
      adl_busy = true;
      for (int i = 0; i < ADL_WIN; i++) {
        int idx = (adl_ring_head + i) % ADL_WIN;
        adl_snap_g[i][0] = adl_ring_g[idx][0]; adl_snap_g[i][1] = adl_ring_g[idx][1]; adl_snap_g[i][2] = adl_ring_g[idx][2];
        adl_snap_b[i][0] = adl_ring_b[idx][0]; adl_snap_b[i][1] = adl_ring_b[idx][1]; adl_snap_b[i][2] = adl_ring_b[idx][2];
        adl_snap_w[i][0] = adl_ring_w[idx][0]; adl_snap_w[i][1] = adl_ring_w[idx][1]; adl_snap_w[i][2] = adl_ring_w[idx][2];
      }
      xTaskNotifyGive(adl_task_handle);
    }
#endif

    float svm = sqrtf(ax * ax + ay * ay + az * az);

    // 2. Co che AI Fall Detection State Machine tai bien
    if (!ai_is_capturing) {
      if (ai_samples_recorded >= AI_PRE_SAMPLES && svm >= AI_IMPACT_TRIGGER_G) {
        ai_is_capturing = true;
        ai_post_samples_left = AI_POST_SAMPLES; // Cho du 100 mau (2.0s) sau va cham
        Serial.printf("\n>>> [AI TRIGGER] Xung va cham %.2fg! Dang thu thap cua so 2.0s...\n", svm);
      }
    } else {
      ai_post_samples_left--;
      if (ai_post_samples_left <= 0) {
        ai_is_capturing = false;

        // Chuyen circular buffer thanh mang tuyen tinh [-50 .. +100]
        static float linear_acc[AI_TOTAL_SAMPLES][3]; // static: tranh tran stack loop (8KB)
        static float linear_gyr[AI_TOTAL_SAMPLES][3];
        int start_idx = (ai_buf_head - AI_TOTAL_SAMPLES + AI_TOTAL_SAMPLES) % AI_TOTAL_SAMPLES;
        for (int i = 0; i < AI_TOTAL_SAMPLES; i++) {
          int idx = (start_idx + i) % AI_TOTAL_SAMPLES;
          linear_acc[i][0] = ai_acc_buf[idx][0];
          linear_acc[i][1] = ai_acc_buf[idx][1];
          linear_acc[i][2] = ai_acc_buf[idx][2];
          linear_gyr[i][0] = ai_gyr_buf[idx][0];
          linear_gyr[i][1] = ai_gyr_buf[idx][1];
          linear_gyr[i][2] = ai_gyr_buf[idx][2];
        }

        // Trich xuat 10 dac trung dong hoc tren ESP32-S3
        float f[10];
        extract_fall_features(linear_acc, linear_gyr, AI_PRE_SAMPLES, f);

        // Suy luan bang mo hinh Random Forest TinyML
        float prob = predict_fall_ai(f);
        ai_last_prob = prob;
        ai_last_tilt_a = f[1];

        Serial.println("\n=======================================================");
        Serial.printf("[AI INFERENCE] Xac suat nga P_fall: %.1f%% (Nguong: %.0f%%)\n", prob * 100.0f, AI_FALL_PROB_THRESH * 100.0f);
        Serial.printf("               Goc nghieng: %.1f° | Bat dong std: %.3fg | Gyro xoay: %.1f dps\n", f[1], f[2], f[9]);

        // KET HOP AI VOI NGUONG VAN TOC XOAY GYRO:
        // Cú ngã thật có lộn nhào xoay cực nhanh (thực tế >= 284 dps, trung vị 758 dps)
        // Người tự nằm xuống giường chỉ xoay người từ từ (thực tế trung vị 28.5 dps, 90% dưới 188 dps)
        if (prob >= AI_FALL_PROB_THRESH && f[9] >= 180.0f) {
          ai_fall_alert_active = true;
          fallNow = true;
          ai_fall_alert_start_time = millis();
          Serial.println(">>> [BÁO ĐỘNG SOS] CẢNH BÁO TÉ NGÃ ĐÃ ĐƯỢC XÁC NHẬN BỞI AI TRÊN ESP32! <<<");

          if (deviceConnected && pFallAlertChar != nullptr) {
            char alertBuf[32];
            snprintf(alertBuf, sizeof(alertBuf), "FALL:%.0f%%:%.1fdeg", prob * 100.0f, f[1]);
            pFallAlertChar->setValue((uint8_t*)alertBuf, strlen(alertBuf));
            pFallAlertChar->notify();
          }
        } else {
          if (prob >= AI_FALL_PROB_THRESH) {
            Serial.printf("[AI REJECT] Xác suất AI cao (%.1f%%) nhưng vận tốc xoay thấp (%.1f dps < 180 dps) -> Nằm xuống giường/đệm có chủ đích.\n", prob * 100.0f, f[9]);
          } else {
            Serial.println("[AI REJECT] Khong phai nga - Hoat dong sinh hoat binh thuong.");
          }
        }
        Serial.println("=======================================================\n");
      }
    }

    // Tu dong tat trang thai bao dong sau 15 giay
    if (ai_fall_alert_active && (now - ai_fall_alert_start_time >= 15000)) {
      ai_fall_alert_active = false;
      if (deviceConnected && pFallAlertChar != nullptr) {
        std::string idleMsg = "STATUS:OK";
        pFallAlertChar->setValue((uint8_t*)idleMsg.c_str(), idleMsg.length());
        pFallAlertChar->notify();
      }
    }

    // 9 x int16 IMU (18 bytes)
    packet[0] = (int16_t)(ax * 1000.0f);
    packet[1] = (int16_t)(ay * 1000.0f);
    packet[2] = (int16_t)(az * 1000.0f);
    packet[3] = (int16_t)(gx * 10.0f);
    packet[4] = (int16_t)(gy * 10.0f);
    packet[5] = (int16_t)(gz * 10.0f);
    packet[6] = (int16_t)(mx * 10.0f);
    packet[7] = (int16_t)(my * 10.0f);
    packet[8] = (int16_t)(mz * 10.0f);

    // 3 x int16 Pulse (them 6 byte -> 24 byte)
    packet[9]  = (int16_t)pulseRawLatest;
    packet[10] = (int16_t)pulseQuickBPM;
    // Neu AI phat hien nga, ghi co dac biet vao packet[11] (-999), nguoc lai truyen IBI binh thuong
    packet[11] = ai_fall_alert_active ? (int16_t)-999 : (int16_t)pulseIBI;

#ifdef ENABLE_CLOUD
#ifdef ENABLE_ADL_CLASSIFIER
    if (accOk) cloud_add(packet, adl_cur_conf_pct ? ADL_CLASS_NAMES[adl_cur_cls] : "unknown", fallNow);
#else
    cloud_add(&packet[9], nullptr, false);
#endif
#endif

    if (deviceConnected && pCharacteristic != nullptr) {
      pCharacteristic->setValue((uint8_t*)packet, sizeof(packet));
      pCharacteristic->notify();
    }

    if (now - lastPrint >= 500) {
      lastPrint = now;
      Serial.printf("ACC[%.2f, %.2f, %.2f] | GYR[%.1f, %.1f, %.1f] | AI: %s | PULSE raw:%d BPM:%d | BLE: %s\n",
                    ax, ay, az, gx, gy, gz,
                    ai_fall_alert_active ? "!!! SOS FALL !!!" : "MONITORING",
                    pulseRawLatest, pulseQuickBPM,
                    deviceConnected ? "DA KET NOI (50Hz)" : "DANG CHO KET NOI");
    }
  } else {
    // Nhuong quyen CPU 1ms cho FreeRTOS de Bluetooth Controller va Host stack xu ly song vo tuyen muot ma
    delay(1);
  }
}
