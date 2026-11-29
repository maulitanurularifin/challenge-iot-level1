#include <WiFi.h>
#include <PubSubClient.h>
#include <DHT.h>

// ================= KONFIGURASI =================
const char* WIFI_SSID   = "Wokwi-GUEST";
const char* WIFI_PASS   = "";
const char* MQTT_SERVER = "broker.emqx.io";
const int   MQTT_PORT   = 1883;
const char* NIM         = "2410020151";   // <-- ganti jika NIM berbeda

#define DHT_PIN  15
#define DHT_TYPE DHT22
#define LED_PIN  2

const unsigned long INTERVAL_PUBLISH = 5000;  // 5 detik

DHT dht(DHT_PIN, DHT_TYPE);
WiFiClient espClient;
PubSubClient client(espClient);

char topicSuhu[64];
char topicLed[64];
char topicStatus[64];

String ledState = "OFF";
unsigned long lastPublish = 0;

void setupWifi() {
  Serial.print("[WIFI] Menghubungkan");
  WiFi.begin(WIFI_SSID, WIFI_PASS);
  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
    Serial.print(".");
  }
  Serial.println();
  Serial.println("[WIFI] Terhubung");
}

void publishStatus() {
  client.publish(topicStatus, ledState.c_str(), true);
  Serial.printf("[MQTT] Publish status: %s -> %s\n", topicStatus, ledState.c_str());
}

void callback(char* topic, byte* payload, unsigned int length) {
  String msg;
  for (unsigned int i = 0; i < length; i++) msg += (char)payload[i];
  msg.trim();
  Serial.printf("[MQTT] Pesan masuk [%s]: %s\n", topic, msg.c_str());

  if (String(topic) == topicLed) {
    if (msg == "ON" || msg == "1") {
      digitalWrite(LED_PIN, HIGH);
      ledState = "ON";
      Serial.println("[AKTUATOR] LED MENYALA");
    } else if (msg == "OFF" || msg == "0") {
      digitalWrite(LED_PIN, LOW);
      ledState = "OFF";
      Serial.println("[AKTUATOR] LED MATI");
    } else {
      Serial.println("[AKTUATOR] Perintah tidak dikenal");
      return;
    }
    publishStatus();
  }
}

void reconnect() {
  while (!client.connected()) {
    Serial.print("[MQTT] Menghubungkan ke broker...");
    String cid = "esp32-" + String(NIM) + "-" + String(random(0xffff), HEX);
    if (client.connect(cid.c_str())) {
      Serial.println(" terhubung");
      client.subscribe(topicLed);
      Serial.printf("[MQTT] Subscribe: %s\n", topicLed);
      publishStatus();
    } else {
      Serial.printf(" gagal (rc=%d), coba lagi 3 detik\n", client.state());
      delay(3000);
    }
  }
}

void setup() {
  Serial.begin(115200);
  pinMode(LED_PIN, OUTPUT);
  digitalWrite(LED_PIN, LOW);
  dht.begin();

  snprintf(topicSuhu,   sizeof(topicSuhu),   "iot/%s/sensor/suhu",  NIM);
  snprintf(topicLed,    sizeof(topicLed),    "iot/%s/aktuator/led", NIM);
  snprintf(topicStatus, sizeof(topicStatus), "iot/%s/status/led",   NIM);

  setupWifi();
  client.setServer(MQTT_SERVER, MQTT_PORT);
  client.setKeepAlive(300);  // simulasi Wokwi berjalan lambat, jadi keepalive dibuat panjang
  client.setCallback(callback);
}

void loop() {
  if (!client.connected()) reconnect();
  client.loop();

  unsigned long now = millis();
  if (now - lastPublish >= INTERVAL_PUBLISH) {
    lastPublish = now;
    float t = dht.readTemperature();
    if (isnan(t)) {
      Serial.println("[SENSOR] Gagal membaca DHT22");
      return;
    }
    char buf[16];
    dtostrf(t, 4, 1, buf);
    client.publish(topicSuhu, buf);
    Serial.printf("[SENSOR] Publish suhu: %s -> %s C\n", topicSuhu, buf);
  }
}
