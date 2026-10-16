// Tudo o que aparece na tela.
#pragma once

#include <Arduino.h>

bool desenhoIniciar();   // false se faltar memória
void desenhoMensagem(const char* linha1, const char* linha2 = "", const char* linha3 = "");
void desenhoAtualizar();   // desenha um quadro
