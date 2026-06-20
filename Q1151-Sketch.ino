/*
 * Sensor Capacitivo de Umidade do Solo v1.2 + ESP32 + MQTT Discovery para Home Assistant
 * Serie Tutorial Maker II - Brincando com Ideias
 *
 * Sensor : Capacitivo v1.2 (NE555), via divisor 100k/270k, no GPIO 34
 * Broker : Mosquitto no Home Assistant (homeassistant.local)
 *
 * Calibracao (sonda + divisor 100k/270k):
 *   AirValue   = 2478  (sonda seca, no ar)
 *   WaterValue = 1120  (sonda submersa ate a marca de referencia)
 *
 * Bibliotecas necessarias:
 *   - PubSubClient  (Nick O'Leary)
 *   (sem ArduinoJson)
 */

#include <WiFi.h>
#include <PubSubClient.h>
#include "senhas.h"  //comentar essa linha: para definir as senhas do próprio sketch (descarta a necessidade do arquivo senhas.h)

// ---------------------------------------------
//  CONFIGURACOES
// ---------------------------------------------
//const char* WIFI_SSID     = "SEU_WIFI";
//const char* WIFI_PASSWORD = "SUA_SENHA_WIFI";

const char* MQTT_BROKER = "homeassistant.local";
const int MQTT_PORT = 1883;
//const char* MQTT_USER     = "SEU_USUARIO_MQTT";
//const char* MQTT_PASSWORD = "SUA_SENHA_MQTT";

const char* CLIENT_ID = "esp32-solo-grama";
const char* TOPIC_STATE = "bki/solo_grama/state";

const char* DISCOVERY_UMIDADE = "homeassistant/sensor/solo_grama/umidade_pct/config";
const char* DISCOVERY_STATUS  = "homeassistant/sensor/solo_grama/status_solo/config";
const char* DISCOVERY_RAW     = "homeassistant/sensor/solo_grama/raw_adc/config";

const int AOUT_PIN = 34;
const int NUM_AMOSTRAS = 20;
const long INTERVAL_MS = 10000;
const long RECONECT_MS = 5000;

// Calibracao (mesma sonda + mesmo divisor usados na bancada)
const int AirValue   = 2672;  // RAW com a sonda seca, no ar
const int WaterValue = 1280;  // RAW com a sonda submersa até a marca de referência

// Faixas de classificacao - referencia para grama/jardim de chao (clima sudeste)
// Ajuste esses dois limites depois de observar a grama por algumas semanas.
const int LIMITE_SECO  = 25;  // 0-25%   -> Seco
const int LIMITE_IDEAL = 55;  // 26-55%  -> Ideal | 56-100% -> Encharcado

// ---------------------------------------------
//  OBJETOS GLOBAIS
// ---------------------------------------------
WiFiClient wifiClient;
PubSubClient mqtt(wifiClient);

unsigned long lastPublish = 0;
unsigned long lastReconect = 0;

// ---------------------------------------------
//  WIFI
// ---------------------------------------------
void verificarWifi() {
  if (WiFi.status() == WL_CONNECTED) return;

  unsigned long agora = millis();
  if (agora - lastReconect < RECONECT_MS) return;
  lastReconect = agora;

  Serial.println("WiFi desconectado! Reconectando...");
  WiFi.disconnect();
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);

  unsigned long inicio = millis();
  while (WiFi.status() != WL_CONNECTED) {
    delay(200);
    Serial.print(".");
  }

  if (WiFi.status() == WL_CONNECTED) {
    Serial.println("\nWiFi reconectado! IP: " + WiFi.localIP().toString());
  } else {
    Serial.println("\nFalhou. Tentara novamente.");
  }
}

// ---------------------------------------------
//  MQTT
// ---------------------------------------------
void verificarMQTT() {
  if (!mqtt.connected()) {
    unsigned long agora = millis();
    if (agora - lastReconect < RECONECT_MS) return;
    lastReconect = agora;

    Serial.print("Reconectando ao MQTT...");
    if (mqtt.connect(CLIENT_ID, MQTT_USER, MQTT_PASSWORD)) {
      Serial.println(" ok!");
    } else {
      Serial.print(" falhou. rc=");
      Serial.println(mqtt.state());
    }
  }
}

// ---------------------------------------------
//  MQTT DISCOVERY
// ---------------------------------------------
void publicarDiscovery() {
  mqtt.setBufferSize(512);

  // --- Umidade (%) ---
  String payloadUmidade = R"({
    "name": "Umidade Solo Grama",
    "state_topic": "bki/solo_grama/state",
    "value_template": "{{ value_json.umidade_pct }}",
    "unit_of_measurement": "%",
    "state_class": "measurement",
    "unique_id": "solo_grama_umidade_pct",
    "suggested_area": "Jardim"
  })";
  mqtt.publish(DISCOVERY_UMIDADE, payloadUmidade.c_str(), true);

  // --- Status do solo ---
  String payloadStatus = R"({
    "name": "Status Solo Grama",
    "state_topic": "bki/solo_grama/state",
    "value_template": "{{ value_json.status_solo }}",
    "unique_id": "solo_grama_status",
    "suggested_area": "Jardim"
  })";
  mqtt.publish(DISCOVERY_STATUS, payloadStatus.c_str(), true);

  // --- RAW ADC (diagnostico) ---
  String payloadRaw = R"({
    "name": "Solo Grama RAW ADC",
    "state_topic": "bki/solo_grama/state",
    "value_template": "{{ value_json.raw_adc }}",
    "state_class": "measurement",
    "unique_id": "solo_grama_raw_adc",
    "suggested_area": "Jardim"
  })";
  mqtt.publish(DISCOVERY_RAW, payloadRaw.c_str(), true);

  Serial.println("MQTT Discovery publicado!");
}

// ---------------------------------------------
//  LEITURA ADC
// ---------------------------------------------
int lerMedia() {
  long soma = 0;
  for (int i = 0; i < NUM_AMOSTRAS; i++) {
    soma += analogRead(AOUT_PIN);
    delay(10);
  }
  return soma / NUM_AMOSTRAS;
}

// ---------------------------------------------
//  CLASSIFICACAO - grama/jardim de chao
// ---------------------------------------------
const char* classificarSolo(int pct) {
  if (pct <= LIMITE_SECO)  return "Seco";
  if (pct <= LIMITE_IDEAL) return "Ideal";
  return "Encharcado";
}

// ---------------------------------------------
//  PUBLICAR LEITURA - sem ArduinoJson
// ---------------------------------------------
void publicarLeitura() {
  int raw = lerMedia();
  int umidade = constrain(map(raw, AirValue, WaterValue, 0, 100), 0, 100);
  const char* status = classificarSolo(umidade);

  char payload[128];
  snprintf(payload, sizeof(payload),
           "{\"umidade_pct\":%d,\"status_solo\":\"%s\",\"raw_adc\":%d}",
           umidade, status, raw);

  if (mqtt.publish(TOPIC_STATE, payload))
    Serial.printf("[SOLO] RAW: %d -> Umidade: %d%% -> %s | OK\n", raw, umidade, status);
  else
    Serial.println("[MQTT] Falha ao publicar.");
}

// ---------------------------------------------
//  SETUP
// ---------------------------------------------
void setup() {
  Serial.begin(115200);
  delay(500);

  analogReadResolution(12);
  analogSetAttenuation(ADC_11db);

  WiFi.mode(WIFI_STA);
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
  Serial.println("=== Solo Capacitivo (Grama) + MQTT Discovery - Brincando com Ideias ===");
  Serial.print("Conectando ao WiFi");
  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
    Serial.print(".");
  }

  Serial.println("\nConectado! IP: " + WiFi.localIP().toString());

  mqtt.setServer(MQTT_BROKER, MQTT_PORT);

  if (mqtt.connect(CLIENT_ID, MQTT_USER, MQTT_PASSWORD)) {
    publicarDiscovery();
    Serial.println("[MQTT] Conectado e discovery publicado!");
  }
}

// ---------------------------------------------
//  LOOP
// ---------------------------------------------
void loop() {
  verificarWifi();

  if (WiFi.status() == WL_CONNECTED) {
    verificarMQTT();A
    mqtt.loop();
  }

  unsigned long agora = millis();
  if (agora - lastPublish >= INTERVAL_MS) {
    lastPublish = agora;
    if (WiFi.status() == WL_CONNECTED && mqtt.connected())
      publicarLeitura();
    else
      Serial.println("Sem conexao - publicacao adiada.");
  }
}
