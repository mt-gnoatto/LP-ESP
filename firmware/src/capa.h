// Capa do álbum: download, decodificação, capa padrão e cor de destaque.
#pragma once

#include <Arduino.h>

// Baixa a capa (JPEG) e reduz para 128x128. largura = largura original da imagem.
bool baixarCapa(const String& url, int largura, uint8_t* R, uint8_t* G, uint8_t* B);

// Decodifica uma capa JPEG que já está na memória.
bool decodificarCapa(const uint8_t* jpeg, size_t tamanho, int largura, uint8_t* R, uint8_t* G, uint8_t* B);

// Capa desenhada quando a música não tem imagem.
void capaPadrao(uint8_t* R, uint8_t* G, uint8_t* B, uint32_t semente);

// Cor mais marcante da capa, ajustada para fundo preto.
void corPredominante(const uint8_t* R, const uint8_t* G, const uint8_t* B, uint8_t cor[3]);
