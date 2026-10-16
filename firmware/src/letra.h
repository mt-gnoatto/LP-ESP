// Letra sincronizada do LRCLIB (lrclib.net), gratuito e sem chave.
#pragma once

#include <Arduino.h>
#include <vector>

#include "estado.h"

struct ResultadoLetra {
  std::vector<LinhaLetra> linhas;
  String aviso;   // vazio quando achou a letra
};

ResultadoLetra buscarLetra(const String& titulo, const String& artista, const String& album, uint32_t duracaoS);
