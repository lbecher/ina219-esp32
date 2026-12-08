#include <WiFi.h>
#include <Wire.h>
#include <Adafruit_INA219.h>

const char* ssid = "Pi 3";
const char* password = "NaNaNiNaNao";

IPAddress local_IP(10, 42, 0, 199);
IPAddress gateway(10, 42, 0, 1);
IPAddress subnet(255, 255, 255, 0);
IPAddress dns(10, 42, 0, 1);

const char* host = "10.42.0.1";
const uint16_t port = 8000;

#define I2C_SDA 21
#define I2C_SCL 22
#define WIFI_LED_PIN 2

Adafruit_INA219 ina219;
WiFiClient client;

const unsigned long interval = 69; // ~14.5 Hz
unsigned long nextSample = 0;

void setup() {
  pinMode(WIFI_LED_PIN, OUTPUT);
  digitalWrite(WIFI_LED_PIN, LOW);

  Serial.begin(115200);
  delay(100);

  Wire.begin(I2C_SDA, I2C_SCL);
  Wire.setClock(400000);

  if (!ina219.begin(&Wire)) {
    Serial.println("Falha ao encontrar o INA219!");
    while (1) delay(10);
  }

  WiFi.mode(WIFI_STA);
  WiFi.persistent(false);
  WiFi.setSleep(false);
  WiFi.setAutoReconnect(true);

  if (!WiFi.config(local_IP, gateway, subnet, dns)) {
    Serial.println("Falha ao definir IP estático.");
  }
  WiFi.begin(ssid, password);

  Serial.print("Conectando ao Wi-Fi...");
  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
    Serial.print(".");
  }
  digitalWrite(WIFI_LED_PIN, HIGH);
  Serial.println("\nConectado! IP: " + WiFi.localIP().toString());

  nextSample = millis();
}

void loop() {
  if (WiFi.status() != WL_CONNECTED) {
    digitalWrite(WIFI_LED_PIN, LOW);
    // espera reconexão
    delay(500);
    return;
  }

  digitalWrite(WIFI_LED_PIN, HIGH);

  if (!client.connected()) {
    client.stop();
    if (!client.connect(host, port, 2000)) {
      delay(500);
      return;
    }
    client.setNoDelay(true);
    Serial.println("Socket TCP conectado!");
    nextSample = millis();
  }

  unsigned long now = millis();
  if ((long)(now - nextSample) < 0) {
    return;
  }
  nextSample += interval;
  if ((long)(now - nextSample) >= 0) {
    nextSample = now + interval;
  }

  float shuntVoltage_mV = ina219.getShuntVoltage_mV();
  float busVoltage_V = ina219.getBusVoltage_V();
  float current_mA = ina219.getCurrent_mA();
  float power_mW = ina219.getPower_mW();

  char payload[96];
  int len = snprintf(payload, sizeof(payload), "%lu,%.3f,%.2f,%.2f,%.2f\n",
                     now, busVoltage_V, shuntVoltage_mV, current_mA, power_mW);

  if (client.write((const uint8_t*)payload, len) != (size_t)len) {
    // força reconexão no próximo ciclo
    client.stop();
  }
}
