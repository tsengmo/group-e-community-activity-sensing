/*
 * Capstone E組 / T12 社區獨居與偽獨居長輩：HC-SR501 PIR 非影像活動感測（PIR 版）
 * 115智慧雨林人才培育計畫｜STEM專題
 *
 * 本檔為 PIR 版韌體，取代同目錄的 T12_LD2420_雷達版.ino（雷達版，僅保留供對照）。
 * 改寫依據：已驗證可用的 PIR 參考韌體（HC-SR501 on GPIO 27、蜂鳴器 on GPIO 26、
 * 每 2 秒上傳、30 秒暖機、30 秒無移動警示），並沿用 E 組原本的 MQTT 主題與
 * payload 格式，使其可直接對接 src/t12CommunityMonitor.js 的 handleSensorAlarm()。
 *
 * ---- 與雷達版的差異（詳見 README「PIR 轉換說明」）----
 * 感測器：LD2420 24GHz 毫米波雷達 -> HC-SR501 PIR 人體紅外線
 * 腳位：雷達 OT2 GPIO27、門磁 GPIO32、警示 LED GPIO25
 *     -> PIR OUT GPIO27、蜂鳴器 GPIO26、電池檢測 GPIO34（沿用已驗證 PIR 參考韌體）
 * 警示：雷達版 4 小時無活動才發警報、僅在警報時發佈一次
 *     -> PIR 版 30 秒無移動即警示（測試用門檻，與已驗證 PIR 參考韌體一致），
 *        每 2 秒定期上傳狀態；正式部署時把 NO_MOTION_LIMIT 改回 4 小時。
 * MQTT：主題沿用 E 組 t12/alarm/<deviceId>；狀態定期上傳至 t12/status/<deviceId>。
 *
 * 接線：
 *   HC-SR501 VCC -> 5V（或 3.3V，視模組而定）、GND -> GND、OUT -> GPIO27
 *   蜂鳴器（有源）+ -> GPIO26、- -> GND
 *   電池（18650，選配）：100k:100k 分壓 -> GPIO34；不接電池時電量欄位僅供參考
 *   注意：HC-SR501 上電後約需 30 秒暖機，本韌體暖機期間不上報警示。
 */

#include <WiFi.h>
#include <PubSubClient.h>

// ===== 必改設定（皆為佔位符，上傳前請填入真實值；勿把真實密碼 commit）=====
const char* WIFI_SSID = "YOUR_WIFI_SSID";   // 2.4 GHz Wi-Fi 專用，ESP32 不支援 5 GHz
const char* WIFI_PASS = "YOUR_WIFI_PASSWORD";
const char* MQTT_SERVER = "broker.emqx.io"; // 公開測試 broker（已驗證可用）。
                                            // E 組原雷達版使用區網 broker 192.168.0.100，
                                            // 若改回區網部署，請改此欄並確保手機/電腦與 ESP32 在同一區網。
const char* DEVICE_ID = "home01";           // 去識別化住戶代號（與 E 組原版一致）

// ===== MQTT 主題（E 組格式）=====
String TOPIC_STATUS; // t12/status/<deviceId>：每 2 秒定期狀態
String TOPIC_ALARM;  // t12/alarm/<deviceId>：警示時發佈，handleSensorAlarm() 的輸入來源

// ===== 腳位（沿用已驗證 PIR 參考韌體）=====
const int PIR_PIN    = 27; // HC-SR501 OUT（HIGH = 偵測到移動）
const int BUZZER_PIN = 26; // 有源蜂鳴器
const int BAT_PIN    = 34; // 電池分壓輸入（ADC1，選配）

// ===== 時序常數（沿用已驗證 PIR 參考韌體）=====
const unsigned long WARMUP_TIME     = 30000; // 30 秒暖機緩衝
const unsigned long NO_MOTION_LIMIT = 30000; // 測試用：30 秒無移動即警示。
                                             // 正式部署請改為 4 小時（4UL*3600*1000），
                                             // 與 E 組原版 IDLE_MS 及 handleSensorAlarm()
                                             // 的 4 小時「高」警示門檻一致。
const unsigned long PUBLISH_INTERVAL = 2000; // 每 2 秒上傳一次
const float CALIB_FACTOR = 2.00;             // 100k:100k 分壓倍率，可用三用電表微調

WiFiClient espClient;
PubSubClient client(espClient);

unsigned long bootTime = 0;
unsigned long lastMotionTime = 0;
unsigned long lastPublishTime = 0;
bool alerted = false;

float readBatteryVoltage() {
  long sum = 0;
  for (int i = 0; i < 16; i++) {
    sum += analogRead(BAT_PIN);
    delay(5);
  }
  float avgRaw = sum / 16.0;
  // ESP32 12-bit ADC（0~4095），參考電壓約 3.3V，再乘上分壓倍率
  float pinVolt = (avgRaw / 4095.0) * 3.3;
  return pinVolt * CALIB_FACTOR;
}

int voltageToPercent(float v) {
  int pct = (int)((v - 3.30) / (4.20 - 3.30) * 100.0);
  if (pct < 0) pct = 0;
  if (pct > 100) pct = 100;
  return pct;
}

void reconnect() {
  while (!client.connected()) {
    String clientId = "ESP32-T12-PIR-" + String(random(0xffff), HEX);
    if (!client.connect(clientId.c_str())) delay(1000);
  }
}

void setup() {
  Serial.begin(115200);
  pinMode(PIR_PIN, INPUT);
  pinMode(BUZZER_PIN, OUTPUT);
  digitalWrite(BUZZER_PIN, LOW);
  analogReadResolution(12);

  TOPIC_STATUS = String("t12/status/") + DEVICE_ID;
  TOPIC_ALARM  = String("t12/alarm/") + DEVICE_ID;

  WiFi.begin(WIFI_SSID, WIFI_PASS);
  while (WiFi.status() != WL_CONNECTED) delay(500);
  Serial.println("WiFi 已連線");

  client.setServer(MQTT_SERVER, 1883);
  bootTime = millis();
  lastMotionTime = bootTime;
}

void loop() {
  if (!client.connected()) reconnect();
  client.loop();

  unsigned long now = millis();

  // ---- 暖機期：不上報警示，只定期回報 WARMUP 狀態 ----
  if (now - bootTime < WARMUP_TIME) {
    lastMotionTime = now;
    if (now - lastPublishTime >= PUBLISH_INTERVAL) {
      float vBat = readBatteryVoltage();
      int batPct = voltageToPercent(vBat);
      // idle_h 保留給 handleSensorAlarm() 的 idleHours 直接取用
      String payload = "{\"sensor\":\"HC-SR501\",\"status\":\"WARMUP\",\"idle\":0,\"idle_h\":0,\"battery\":" + String(batPct) + ",\"voltage\":" + String(vBat, 2) + "}";
      client.publish(TOPIC_STATUS.c_str(), payload.c_str());
      Serial.println("上傳: " + payload);
      lastPublishTime = now;
    }
    return;
  }

  if (digitalRead(PIR_PIN) == HIGH) {
    lastMotionTime = now;
    alerted = false;
    digitalWrite(BUZZER_PIN, LOW);
  } else if (now - lastMotionTime >= NO_MOTION_LIMIT) {
    if (!alerted) {
      // 首次進入警示：向 E 組警示主題發佈一次警報。
      // payload 格式與 E 組原雷達版完全相同，僅 sensor 欄位改為 HC-SR501，
      // handleSensorAlarm({ deviceId, idleHours: idle_h, sensorType }) 可直接取用。
      alerted = true;
      float idleHours = (now - lastMotionTime) / 3600000.0;
      String alarmPayload = "{\"sensor\":\"HC-SR501\",\"idle_h\":" + String(idleHours, 3) + "}";
      client.publish(TOPIC_ALARM.c_str(), alarmPayload.c_str());
      Serial.println("無活動警示! " + alarmPayload);
    }
    digitalWrite(BUZZER_PIN, (now % 1000) < 300 ? HIGH : LOW);
  }

  // ---- 每 2 秒定期上傳狀態（E 組原雷達版沒有定期上傳，此為 PIR 版新增）----
  if (now - lastPublishTime >= PUBLISH_INTERVAL) {
    unsigned long idleSec = (now - lastMotionTime) / 1000;
    float idleHours = idleSec / 3600.0;
    float vBat = readBatteryVoltage();
    int batPct = voltageToPercent(vBat);
    String status = alerted ? "ALERT" : "NORMAL";
    String payload = "{\"sensor\":\"HC-SR501\",\"status\":\"" + status + "\",\"idle\":" + String(idleSec) + ",\"idle_h\":" + String(idleHours, 3) + ",\"battery\":" + String(batPct) + ",\"voltage\":" + String(vBat, 2) + "}";
    client.publish(TOPIC_STATUS.c_str(), payload.c_str());
    Serial.println("上傳: " + payload);
    lastPublishTime = now;
  }
}
