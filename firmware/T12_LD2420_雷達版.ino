/*
 * Capstone E組 / T12 社區獨居與偽獨居長輩：24GHz 毫米波雷達 (LD2420) 非影像活動感測
 * 115智慧雨林人才培育計畫｜STEM專題
 * 優勢：可偵測呼吸微動（靜坐或跌倒昏迷不誤報為無人）、不受高溫影響、可隱藏於燈具/面板內
 * 腳位：LD2420 TX->GPIO16(RX2), RX->GPIO17(TX2), OT2(存在輸出)->GPIO27；門磁->GPIO32；警示LED->GPIO25
 */
#include <WiFi.h>
#include <PubSubClient.h>

// ===== 必改設定 =====
const char* WIFI_SSID = "YOUR_WIFI_SSID";
const char* WIFI_PASS = "YOUR_WIFI_PASSWORD";
const char* MQTT_IP   = "192.168.0.100";
const char* DEVICE_ID = "home01";                 // 去識別化住戶代號
const unsigned long IDLE_MS = 4ULL * 3600 * 1000; // 4小時無活動/無人偵測警示

// ===== 腳位 =====
const int PIN_RADAR_OUT = 27; // LD2420 OT2 數位輸出 (HIGH=有人存在/微動)
const int PIN_DOOR      = 32; // 門磁開關 (另一端接 GND)
const int PIN_LED       = 25; // 警示 LED

WiFiClient net;
PubSubClient mqtt(net);

unsigned long lastAct = 0;
bool alarmed = false;
bool lastDoor = false;

void setup() {
  Serial.begin(115200);
  Serial2.begin(115200, SERIAL_8N1, 16, 17); // LD2420 UART (進階距離/靈敏度調參用)
  pinMode(PIN_RADAR_OUT, INPUT);
  pinMode(PIN_DOOR, INPUT_PULLUP);
  pinMode(PIN_LED, OUTPUT);

  WiFi.begin(WIFI_SSID, WIFI_PASS);
  while (WiFi.status() != WL_CONNECTED) delay(300);
  mqtt.setServer(MQTT_IP, 1883);
  lastAct = millis();
}

void loop() {
  if (!mqtt.connected()) {
    delay(500);
    mqtt.connect(DEVICE_ID);
  }
  mqtt.loop();

  bool presence = digitalRead(PIN_RADAR_OUT) == HIGH;
  bool door     = digitalRead(PIN_DOOR) == LOW;

  if (presence || (door != lastDoor)) {
    lastAct = millis();
    alarmed = false;
  }
  lastDoor = door;

  if (millis() - lastAct > IDLE_MS && !alarmed) {
    alarmed = true;
    Serial.println("LD2420 無活動警示!");
    if (mqtt.connected()) {
      String payload = String("{\"sensor\":\"LD2420\",\"idle_h\":")
                     + String((millis() - lastAct) / 3600000UL) + "}";
      mqtt.publish((String("t12/alarm/") + DEVICE_ID).c_str(), payload.c_str());
    }
  }

  if (alarmed)
    digitalWrite(PIN_LED, (millis() % 1000) < 500 ? HIGH : LOW);
  else
    digitalWrite(PIN_LED, LOW);

  delay(200);
}
