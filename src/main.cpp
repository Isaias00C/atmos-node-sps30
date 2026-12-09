#include <Arduino.h>
#include <Wire.h>
#include <WiFi.h>
#include <PubSubClient.h>
#include <SensirionI2cSps30.h>
#include "secrets.h"

const char* ID_NO = "no-01";
const char* BROKER = "broker.hivemq.com";
const uint16_t PORTA = 1883;
const char* TOPICO = "isaias/sps30/alertas";
const unsigned long INTERVALO_MS = 10000;

SensirionI2cSps30 sensor;
WiFiClient rede;
PubSubClient mqtt(rede);

void conectarWiFi() {
  if (WiFi.status() == WL_CONNECTED) return;

  Serial.print("Conectando ao Wi-Fi");
  WiFi.mode(WIFI_STA);
  WiFi.begin(WIFI_SSID, WIFI_SENHA);
  for (int i = 0; i < 40 && WiFi.status() != WL_CONNECTED; i++) {
    delay(500);
    Serial.print(".");
  }
  Serial.println(WiFi.status() == WL_CONNECTED ? " ok" : " falhou");
}

void conectarMQTT() {
  while (!mqtt.connected()) {
    conectarWiFi();
    if (WiFi.status() != WL_CONNECTED) continue;

    // O ID do cliente precisa ser unico no broker publico
    String cliente = String(ID_NO) + "-" + String((uint32_t)ESP.getEfuseMac(), HEX);
    if (mqtt.connect(cliente.c_str())) {
      Serial.println("MQTT conectado");
    } else {
      Serial.printf("MQTT falhou (estado %d), tentando em 5 s\n", mqtt.state());
      delay(5000);
    }
  }
}

void setup() {
  Serial.begin(115200);

  Wire.begin(21, 22);
  Wire.setClock(100000);
  sensor.begin(Wire, SPS30_I2C_ADDR_69);
  sensor.stopMeasurement();
  if (sensor.startMeasurement(SPS30_OUTPUT_FORMAT_OUTPUT_FORMAT_FLOAT) != 0) {
    Serial.println("Falha ao iniciar a medicao");
  }

  mqtt.setServer(BROKER, PORTA);
}

void loop() {
  conectarMQTT();
  mqtt.loop();

  static unsigned long ultimoEnvio = 0;
  if (millis() - ultimoEnvio < INTERVALO_MS) return;
  ultimoEnvio = millis();

  float pm1, pm25, pm4, pm10, n05, n1, n25, n4, n10, tamanho;
  if (sensor.readMeasurementValuesFloat(pm1, pm25, pm4, pm10, n05, n1,
                                        n25, n4, n10, tamanho) != 0) {
    Serial.println("Erro na leitura do SPS30");
    return;
  }

  // temperatura e umidade vao como null ate existir o sensor
  char payload[200];
  snprintf(payload, sizeof(payload),
           "{\"id\":\"%s\",\"pm1\":%.1f,\"pm25\":%.1f,\"pm4\":%.1f,\"pm10\":%.1f,"
           "\"temperatura\":null,\"umidade\":null}",
           ID_NO, pm1, pm25, pm4, pm10);

  bool ok = mqtt.publish(TOPICO, payload);
  Serial.printf("%s %s\n", ok ? "Enviado:" : "Falha ao enviar:", payload);
}