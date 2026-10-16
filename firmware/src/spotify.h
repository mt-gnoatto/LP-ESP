// Conta do Spotify: login, consulta da música atual e comandos.
// Também cria a tarefa de rede, usada nos dois modos.
#pragma once

#include <Arduino.h>

namespace spotify {

enum class Comando : uint8_t { Anterior, TocarPausar, Proxima };

void iniciar();
bool temConta();
String linkAutorizacao();
bool conectarComEndereco(const String& endereco, String& erro);   // endereço com ?code=... colado na página
void desconectar();
void enviarComando(Comando c);

}  // namespace spotify
