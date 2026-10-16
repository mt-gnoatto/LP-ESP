// Modo PC: o programa pc/tela_pc.py envia o que está tocando no Windows (POST /pc a cada segundo).
#pragma once

#include <Arduino.h>

namespace pc {

struct FaixaNova {
  String id, titulo, artista, album;
  uint32_t duracaoMs = 0;
  const uint8_t* jpeg = nullptr;   // capa 128x128, ou nullptr se não tiver
  size_t tamanhoJpeg = 0;
};

void iniciar();
void reiniciar();                         // ao trocar para o modo PC
String receber(const String& corpo);      // trata o POST /pc e devolve a resposta
bool pegarFaixaNova(FaixaNova& f);        // usado pela tarefa de rede
void verificarContato();                  // sem notícia do PC: nada tocando
void enviarComando(const String& acao);   // "anterior", "tocar" ou "proxima"
bool programaAberto();

}  // namespace pc
