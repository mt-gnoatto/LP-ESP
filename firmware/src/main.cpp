// Tela de música com ESP32-S3.
// Núcleo 0: tarefa de rede (Spotify ou PC, capa e letra).
// Núcleo 1: desenho da tela e página de configuração.

#include <Arduino.h>
#include <ESPmDNS.h>
#include <WiFi.h>
#include <time.h>

#include "config.h"
#include "desenho.h"
#include "estado.h"
#include "pc.h"
#include "spotify.h"
#include "web.h"

void conectarWiFi() {
  WiFi.mode(WIFI_STA);
  WiFi.setSleep(false);
  WiFi.setAutoReconnect(true);
  WiFi.begin(WIFI_NOME, WIFI_SENHA);

  uint32_t tentativa = millis();
  bool falhou = false;
  while (WiFi.status() != WL_CONNECTED) {
    if (falhou) {
      desenhoMensagem("Wi-Fi não conectou", "confira o nome e a senha no .env", WIFI_NOME);
    } else {
      String texto = String("Conectando ao Wi-Fi") + String("...").substring(0, (millis() / 400) % 4);
      desenhoMensagem(texto.c_str(), WIFI_NOME);
    }
    if (millis() - tentativa > 20000) {
      falhou = true;
      WiFi.disconnect();
      WiFi.begin(WIFI_NOME, WIFI_SENHA);
      tentativa = millis();
    }
    delay(400);
  }
  enderecoIP = WiFi.localIP().toString();
  Serial.printf("Wi-Fi conectado: http://%s\n", enderecoIP.c_str());
}

void setup() {
  Serial.begin(115200);
  delay(300);

  estadoIniciar();
  webCarregarAjustes();
  if (!desenhoIniciar()) {
    Serial.println("Sem memória: confira se a PSRAM está ativa.");
    while (true) delay(1000);
  }

  conectarWiFi();
  configTzTime(FUSO_HORARIO, "pool.ntp.org", "a.st1.ntp.br");
  MDNS.begin(NOME_NA_REDE);
  webIniciar();
  pc::iniciar();
  spotify::iniciar();
}

void loop() {
  webAtender();
  desenhoAtualizar();
}
