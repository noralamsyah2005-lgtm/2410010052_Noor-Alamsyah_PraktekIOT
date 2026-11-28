/*
  Proyek Mini: Dashboard Node-RED untuk Kontrol Relay dan Monitoring Suhu
  Perangkat : ESP32 + DHT22 + Relay (GPIO 26) + LED (GPIO 2)

  Library yang dibutuhkan (Library Manager):
   - PubSubClient (Nick O'Leary)
   - DHT sensor library (Adafruit) + Adafruit Unified Sensor
*/

#include <WiFi.h>
#include <PubSubClient.h>
#include <DHT.h>

// ====== GANTI SESUAI DATA KAMU ======
const char* WIFI_SSID = "NAMA_WIFI";
const char* WIFI_PASS = "PASSWORD_WIFI";
const char* NIM       = "2410010052";          // contoh: "2210123456"
// ====================================

const char* MQTT_SERVER = "broker.hivemq.com";  // harus sama dengan broker di Node-RED
const int   MQTT_PORT   = 1883;

// Pin
#define DHT_PIN    4     // pin data DHT22
#define DHT_TYPE   DHT22
#define RELAY_PIN  26
#define LED_PIN    2

// Jika modul relay aktif LOW (umum), ubah ke true
const bool RELAY_ACTIVE_LOW = false;

// PWM
const int PWM_FREQ = 5000;
const int PWM_RES  = 8;      // 8 bit -> 0-255

DHT dht(DHT_PIN, DHT_TYPE);
WiFiClient espClient;
PubSubClient client(espClient);

String topicSuhu, topicRelay, topicPwm;
unsigned long lastPublish = 0;
const unsigned long PUBLISH_INTERVAL = 3000;  // 3 detik

void setRelay(bool on) {
  bool level = RELAY_ACTIVE_LOW ? !on : on;
  digitalWrite(RELAY_PIN, level ? HIGH : LOW);
}

void setPwm(int value) {
  value = constrain(value, 0, 255);
#if ESP_ARDUINO_VERSION_MAJOR >= 3
  ledcWrite(LED_PIN, value);
#else
  ledcWrite(0, value);
#endif
}

void callback(char* topic, byte* payload, unsigned int length) {
  String msg;
  for (unsigned int i = 0; i < length; i++) msg += (char)payload[i];
  msg.trim();
  String t = String(topic);

  Serial.print("Pesan masuk [");
  Serial.print(t);
  Serial.print("]: ");
  Serial.println(msg);

  if (t == topicRelay) {
    if (msg.equalsIgnoreCase("ON")) {
      setRelay(true);
    } else if (msg.equalsIgnoreCase("OFF")) {
      setRelay(false);
    }
  } else if (t == topicPwm) {
    setPwm(msg.toInt());
  }
}

void connectWiFi() {
  Serial.print("Menghubungkan WiFi");
  WiFi.mode(WIFI_STA);
  WiFi.begin(WIFI_SSID, WIFI_PASS);
  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
    Serial.print(".");
  }
  Serial.println("\nWiFi terhubung, IP: " + WiFi.localIP().toString());
}

void reconnectMQTT() {
  while (!client.connected()) {
    String clientId = "esp32-" + String(NIM) + "-" + String(random(0xffff), HEX);
    Serial.print("Menghubungkan MQTT...");
    if (client.connect(clientId.c_str())) {
      Serial.println("terhubung");
      client.subscribe(topicRelay.c_str());
      client.subscribe(topicPwm.c_str());
    } else {
      Serial.print("gagal, rc=");
      Serial.println(client.state());
      delay(2000);
    }
  }
}

void setup() {
  Serial.begin(115200);

  pinMode(RELAY_PIN, OUTPUT);
  setRelay(false);

#if ESP_ARDUINO_VERSION_MAJOR >= 3
  ledcAttach(LED_PIN, PWM_FREQ, PWM_RES);
#else
  ledcSetup(0, PWM_FREQ, PWM_RES);
  ledcAttachPin(LED_PIN, 0);
#endif
  setPwm(0);

  dht.begin();

  topicSuhu  = "iot/" + String(NIM) + "/sensor/suhu";
  topicRelay = "iot/" + String(NIM) + "/aktuator/relay";
  topicPwm   = "iot/" + String(NIM) + "/aktuator/pwm";

  connectWiFi();
  client.setServer(MQTT_SERVER, MQTT_PORT);
  client.setCallback(callback);
}

void loop() {
  if (WiFi.status() != WL_CONNECTED) connectWiFi();
  if (!client.connected()) reconnectMQTT();
  client.loop();

  unsigned long now = millis();
  if (now - lastPublish >= PUBLISH_INTERVAL) {
    lastPublish = now;
    float suhu = dht.readTemperature();
    if (isnan(suhu)) {
      Serial.println("Gagal membaca DHT22!");
    } else {
      char buf[10];
      dtostrf(suhu, 1, 1, buf);
      client.publish(topicSuhu.c_str(), buf);
      Serial.print("Suhu dikirim: ");
      Serial.println(buf);
    }
  }
}
