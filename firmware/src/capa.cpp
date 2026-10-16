#include "capa.h"

#define LGFX_USE_V1
#include <HTTPClient.h>
#include <LovyanGFX.hpp>
#include <NetworkClientSecure.h>

#include "estado.h"

namespace {

constexpr size_t TAMANHO_MAX_JPEG = 400 * 1024;
uint8_t* bufJpeg = nullptr;
LGFX_Sprite decodificador;   // sprite fora da tela usado para decodificar o JPEG
bool decodificadorPronto = false;

inline uint8_t u8(float v) { return v <= 0 ? 0 : (v >= 255 ? 255 : (uint8_t)v); }

void rgbParaHsv(float r, float g, float b, float& h, float& s, float& v) {
  float mx = fmaxf(r, fmaxf(g, b)), mn = fminf(r, fminf(g, b));
  float d = mx - mn;
  v = mx;
  s = mx > 0 ? d / mx : 0;
  if (d <= 0) { h = 0; return; }
  if (mx == r) h = fmodf((g - b) / d, 6.0f);
  else if (mx == g) h = (b - r) / d + 2;
  else h = (r - g) / d + 4;
  h /= 6.0f;
  if (h < 0) h += 1;
}

void hsvParaRgb(float h, float s, float v, float& r, float& g, float& b) {
  float i = floorf(h * 6), f = h * 6 - i;
  float p = v * (1 - s), q = v * (1 - f * s), t = v * (1 - (1 - f) * s);
  switch (((int)i) % 6) {
    case 0: r = v; g = t; b = p; break;
    case 1: r = q; g = v; b = p; break;
    case 2: r = p; g = v; b = t; break;
    case 3: r = p; g = q; b = v; break;
    case 4: r = t; g = p; b = v; break;
    default: r = v; g = p; b = q; break;
  }
}

}  // namespace

bool decodificarCapa(const uint8_t* jpeg, size_t tamanho, int largura, uint8_t* R, uint8_t* G, uint8_t* B) {
  if (!decodificadorPronto) {
    decodificador.setColorDepth(16);
    decodificador.setPsram(true);
    decodificadorPronto = decodificador.createSprite(TEX, TEX);
  }
  if (!decodificadorPronto || tamanho < 100) return false;

  float escala = TEX / (float)(largura > 0 ? largura : 300);
  decodificador.fillScreen(TFT_BLACK);
  if (!decodificador.drawJpg(jpeg, tamanho, 0, 0, TEX, TEX, 0, 0, escala, escala)) return false;

  lgfx::bgr888_t linha[TEX];
  for (int y = 0; y < TEX; y++) {
    decodificador.readRectRGB(0, y, TEX, 1, linha);
    for (int x = 0; x < TEX; x++) {
      int i = y * TEX + x;
      R[i] = linha[x].R8();
      G[i] = linha[x].G8();
      B[i] = linha[x].B8();
    }
  }
  return true;
}

bool baixarCapa(const String& url, int largura, uint8_t* R, uint8_t* G, uint8_t* B) {
  if (url.isEmpty()) return false;
  if (!bufJpeg) bufJpeg = alocaPsram(TAMANHO_MAX_JPEG);
  if (!bufJpeg) return false;

  NetworkClientSecure cliente;
  cliente.useBuiltinCACertBundle();
  HTTPClient http;
  http.useHTTP10(true);
  http.setTimeout(8000);
  if (!http.begin(cliente, url)) return false;
  int codigo = http.GET();
  if (codigo != 200) {
    http.end();
    return false;
  }

  int tamanho = http.getSize();
  auto* stream = http.getStreamPtr();
  size_t lidos = 0;
  uint32_t inicio = millis();
  while ((tamanho < 0 || lidos < (size_t)tamanho) && lidos < TAMANHO_MAX_JPEG && millis() - inicio < 10000) {
    size_t disponivel = stream->available();
    if (disponivel) {
      lidos += stream->readBytes(bufJpeg + lidos, min(disponivel, TAMANHO_MAX_JPEG - lidos));
    } else if (!http.connected()) {
      break;
    } else {
      delay(2);
    }
  }
  http.end();
  return decodificarCapa(bufJpeg, lidos, largura, R, G, B);
}

void capaPadrao(uint8_t* R, uint8_t* G, uint8_t* B, uint32_t semente) {
  static const uint8_t pal[3][6][3] = {
    {{26, 11, 74}, {122, 31, 140}, {255, 106, 61}, {20, 8, 39}, {255, 227, 107}, {255, 61, 122}},
    {{4, 33, 58}, {11, 110, 138}, {95, 225, 201}, {2, 16, 24}, {233, 255, 248}, {63, 182, 255}},
    {{42, 13, 5}, {138, 42, 18}, {255, 178, 61}, {18, 5, 3}, {255, 241, 194}, {255, 90, 31}}};
  const uint8_t(*p)[3] = pal[semente % 3];

  for (int y = 0; y < TEX; y++) {
    float v = y / 127.0f;
    float c[3];
    for (int k = 0; k < 3; k++) {
      if (v < 0.55f) c[k] = p[0][k] + (p[1][k] - p[0][k]) * (v / 0.55f);
      else if (v < 0.62f) c[k] = p[1][k] + (p[2][k] - p[1][k]) * ((v - 0.55f) / 0.07f);
      else c[k] = p[2][k] + (p[3][k] - p[2][k]) * ((v - 0.62f) / 0.38f);
    }
    for (int x = 0; x < TEX; x++) {
      float r = c[0], gg = c[1], b = c[2];
      int dx = x - 64, dy = y - 62;
      bool faixa = (y > 62) && ((y / 5) % 2 == 0);
      if (dx * dx + dy * dy < 28 * 28 && !faixa) {
        float s = (y - 34) / 56.0f;
        r = p[4][0] + (p[5][0] - p[4][0]) * s;
        gg = p[4][1] + (p[5][1] - p[4][1]) * s;
        b = p[4][2] + (p[5][2] - p[4][2]) * s;
      }
      if (y >= 92) {
        int d = y - 92;
        bool linhaH = (d == 0 || d == 3 || d == 8 || d == 15 || d == 24 || d == 34);
        int espalha = (x - 64) * 26 / (d + 6);
        if (linhaH || espalha % 12 == 0) { r = (r + 79) / 2; gg = (gg + 227) / 2; b = (b + 255) / 2; }
      }
      int i = y * TEX + x;
      R[i] = u8(r); G[i] = u8(gg); B[i] = u8(b);
    }
  }
}

void corPredominante(const uint8_t* R, const uint8_t* G, const uint8_t* B, uint8_t cor[3]) {
  constexpr int FAIXAS = 24;
  float hist[FAIXAS] = {0};
  int coloridos = 0;

  // histograma de matiz dos pixels coloridos (amostra de 32x32)
  for (int y = 0; y < TEX; y += 4) {
    for (int x = 0; x < TEX; x += 4) {
      int i = y * TEX + x;
      float h, s, v;
      rgbParaHsv(R[i] / 255.0f, G[i] / 255.0f, B[i] / 255.0f, h, s, v);
      if (s > 0.3f && v > 0.25f) {
        hist[((int)(h * FAIXAS)) % FAIXAS] += s * v;
        coloridos++;
      }
    }
  }
  if (coloridos < 20) {   // capa quase preto e branco
    cor[0] = 56; cor[1] = 230; cor[2] = 255;
    return;
  }
  int melhor = 0;
  for (int k = 1; k < FAIXAS; k++) if (hist[k] > hist[melhor]) melhor = k;

  // média das cores do matiz mais comum
  float sr = 0, sg = 0, sb = 0, peso = 0;
  for (int y = 0; y < TEX; y += 4) {
    for (int x = 0; x < TEX; x += 4) {
      int i = y * TEX + x;
      float r = R[i] / 255.0f, gg = G[i] / 255.0f, b = B[i] / 255.0f, h, s, v;
      rgbParaHsv(r, gg, b, h, s, v);
      if (s > 0.3f && v > 0.25f && ((int)(h * FAIXAS)) % FAIXAS == melhor) {
        float w = s * v;
        sr += r * w; sg += gg * w; sb += b * w; peso += w;
      }
    }
  }
  float h, s, v, r, gg, b;
  rgbParaHsv(sr / peso, sg / peso, sb / peso, h, s, v);
  s = fminf(fmaxf(s, 0.5f), 0.85f);
  hsvParaRgb(h, s, 1.0f, r, gg, b);

  // clareia cores escuras para aparecerem no fundo preto
  float luminancia = 0.2126f * r + 0.7152f * gg + 0.0722f * b;
  if (luminancia < 0.5f) {
    float m = (0.5f - luminancia) / (1 - luminancia);
    r += (1 - r) * m; gg += (1 - gg) * m; b += (1 - b) * m;
  }
  cor[0] = u8(r * 255); cor[1] = u8(gg * 255); cor[2] = u8(b * 255);
}
