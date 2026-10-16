// Estado compartilhado entre a tarefa de rede (núcleo 0) e o loop de desenho (núcleo 1).
// Todo acesso a "g" deve ser feito com uma Trava.
#pragma once

#include <Arduino.h>
#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>
#include <vector>

constexpr int TEX = 128;   // tamanho da capa
constexpr int TEX_PIXELS = TEX * TEX;

struct LinhaLetra {
  uint32_t ms;
  String texto;
};

enum class Fonte : uint8_t { Spotify, PC };
enum class Conexao : uint8_t { SemConta, Conectando, Conectado, Erro };

struct Compartilhado {
  // música atual
  bool ativa = false;
  bool tocando = false;
  String idFaixa;
  uint32_t progressoMs = 0;
  uint32_t duracaoMs = 0;
  uint32_t lidoEm = 0;   // millis() da leitura do progresso

  // próxima faixa a entrar na tela
  bool faixaPronta = false;
  String novoTitulo, novoArtista;
  uint8_t *novR = nullptr, *novG = nullptr, *novB = nullptr;
  uint8_t novaCor[3] = {56, 230, 255};

  // letra
  std::vector<LinhaLetra> letra;
  String avisoLetra;
  uint32_t versaoLetra = 0;

  Conexao conexao = Conexao::SemConta;
  String mensagemErro;
};

extern Compartilhado g;
extern SemaphoreHandle_t travaEstado;

// Trava o estado até o fim do bloco.
class Trava {
 public:
  Trava() { xSemaphoreTake(travaEstado, portMAX_DELAY); }
  ~Trava() { xSemaphoreGive(travaEstado); }
  Trava(const Trava&) = delete;
  Trava& operator=(const Trava&) = delete;
};

// Ajustes da página de configuração, salvos na memória do ESP.
struct Ajustes {
  Fonte fonte = Fonte::Spotify;
  bool barras = false;
  bool letra = true;
  uint8_t brilho = 160;
  int16_t adiantarLetraMs = 600;
};
extern Ajustes ajustes;

extern String enderecoIP;

void estadoIniciar();
uint8_t* alocaPsram(size_t n);
String codificarUrl(const String& texto);
uint32_t hashTexto(const String& s);
