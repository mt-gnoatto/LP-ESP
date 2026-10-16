// Configurações do projeto. Os dados pessoais vêm do .env (lido por scripts/carregar_env.py).
#pragma once

#include <stdint.h>

#ifndef SPOTIFY_CLIENT_ID
#define SPOTIFY_CLIENT_ID ""
#endif
#ifndef SPOTIFY_CLIENT_SECRET
#define SPOTIFY_CLIENT_SECRET ""
#endif
#ifndef SPOTIFY_REFRESH_TOKEN
#define SPOTIFY_REFRESH_TOKEN ""
#endif
#ifndef FUSO_HORARIO
#define FUSO_HORARIO "<-03>3"   // horário de Brasília
#endif
#ifndef NOME_NA_REDE
#define NOME_NA_REDE "tela"     // http://tela.local
#endif

// Precisa estar cadastrado igual no painel do Spotify.
#define SPOTIFY_REDIRECT_URI "http://127.0.0.1:8888/callback"
#define SPOTIFY_ESCOPOS "user-read-currently-playing user-read-playback-state user-modify-playback-state"

// Pinos da tela ILI9341
constexpr int PINO_SCK = 12;
constexpr int PINO_MOSI = 11;
constexpr int PINO_MISO = 13;
constexpr int PINO_DC = 9;
constexpr int PINO_CS = 10;
constexpr int PINO_RST = 8;
constexpr int PINO_LUZ = 14;

// Tempos
constexpr uint32_t CONSULTA_TOCANDO_MS = 2000;        // consulta ao Spotify com música tocando
constexpr uint32_t CONSULTA_PARADO_MS = 4000;         // consulta ao Spotify sem música
constexpr uint32_t TEMPO_PARA_RELOGIO_MS = 60000;     // sem música por 1 min: relógio
constexpr uint32_t TEMPO_PARA_ESCURECER_MS = 600000;  // sem música por 10 min: metade do brilho
