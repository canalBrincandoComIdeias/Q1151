/*
  Calibração - Sensor de Umidade do Solo Capacitivo v1.2 (NE555)
  Placa: ESP32 DevKit 36 pinos (WROOM-32)

  OBJETIVO
  Este sketch não calcula umidade ainda. Ele só serve para você
  tirar os dois valores de referência (âncoras) que toda calibração
  desse tipo de sensor capacitivo precisa:

    AirValue   -> leitura com a sonda seca, no ar (solo "0%")
    WaterValue -> leitura com a sonda submersa em água até a linha
                  marcada na placa (solo "100%")

  COMO USAR
  1) AOUT_PIN já está em 34 (ADC1, livre de conflito com o WiFi).
     Ligue: VCC -> 3V3 do DevKit | GND -> GND | AOUT -> GPIO34
  2) Suba o sketch e abra o Serial Monitor em 115200 baud.
  3) Com a sonda seca e ao ar livre (sem tocar em nada), espere a
     leitura estabilizar por ~15s e anote o valor de RAW. Esse é o
     seu AirValue.
  4) Mergulhe a sonda num copo de água até a linha de imersão marcada
     na placa, espere estabilizar de novo e anote o RAW. Esse é o
     seu WaterValue.
  5) Guarde os dois números — eles entram no próximo sketch, o que
     já converte a leitura em % de umidade relativa.
*/

#define AOUT_PIN 34         // GPIO34 (ADC1_CH6) ligado ao AOUT do sensor
#define NUM_AMOSTRAS 20     // média móvel simples p/ reduzir ruído do ADC

//1280
//2672

int lerMedia() {
  long soma = 0;
  for (int i = 0; i < NUM_AMOSTRAS; i++) {
    soma += analogRead(AOUT_PIN);
    delay(10);
  }
  return soma / NUM_AMOSTRAS;
}

void setup() {
  Serial.begin(115200);
  delay(500);
  analogReadResolution(12);        // 0-4095
  analogSetAttenuation(ADC_11db);  // permite ler até ~3.3V
  Serial.println("Calibracao do sensor de umidade do solo - aguardando leituras...");
}

void loop() {
  int raw = lerMedia();

  Serial.print("RAW: ");
  Serial.println(raw);

  delay(500);
}
