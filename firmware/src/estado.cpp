#include "estado.h"

#include <esp_heap_caps.h>

Compartilhado g;
SemaphoreHandle_t travaEstado = nullptr;
Ajustes ajustes;
String enderecoIP;

uint8_t* alocaPsram(size_t n) {
  void* p = heap_caps_malloc(n, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
  if (!p) p = malloc(n);
  return (uint8_t*)p;
}

void estadoIniciar() {
  travaEstado = xSemaphoreCreateMutex();
  g.novR = alocaPsram(TEX_PIXELS);
  g.novG = alocaPsram(TEX_PIXELS);
  g.novB = alocaPsram(TEX_PIXELS);
}

String codificarUrl(const String& texto) {
  static const char* hex = "0123456789ABCDEF";
  String saida;
  saida.reserve(texto.length() * 3);
  for (size_t i = 0; i < texto.length(); i++) {
    uint8_t c = (uint8_t)texto[i];
    if (isalnum(c) || c == '-' || c == '_' || c == '.' || c == '~') {
      saida += (char)c;
    } else {
      saida += '%';
      saida += hex[c >> 4];
      saida += hex[c & 15];
    }
  }
  return saida;
}

uint32_t hashTexto(const String& s) {
  uint32_t h = 7;
  for (size_t i = 0; i < s.length(); i++) h = h * 31 + (uint8_t)s[i];
  return h;
}
