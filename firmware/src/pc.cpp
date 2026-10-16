#include "pc.h"

#include <ArduinoJson.h>
#include <mbedtls/base64.h>

#include "estado.h"

namespace pc {
namespace {

constexpr size_t TAMANHO_MAX_JPEG = 48 * 1024;
constexpr uint32_t SEM_CONTATO_MS = 8000;

// protegidos pela Trava
uint8_t* jpegRecebido = nullptr;
uint8_t* jpegTarefa = nullptr;
size_t tamanhoRecebido = 0;
FaixaNova pendente;
bool temPendente = false;
String idComCapa;   // última faixa que chegou com capa
String comando;
uint32_t ultimoContato = 0;

}  // namespace

void iniciar() {
  jpegRecebido = alocaPsram(TAMANHO_MAX_JPEG);
  jpegTarefa = alocaPsram(TAMANHO_MAX_JPEG);
}

void reiniciar() {
  Trava t;
  temPendente = false;
  idComCapa = comando = "";
}

static void atualizar(JsonDocument& doc, JsonDocument& resposta) {
  String id = doc["id"] | "";
  bool ativa = (doc["ativa"] | false) && id.length();

  Trava t;
  ultimoContato = millis();
  g.conexao = Conexao::Conectado;
  g.ativa = ativa;
  g.tocando = ativa && (doc["tocando"] | false);
  if (ativa) {
    g.idFaixa = id;
    g.progressoMs = doc["progresso_ms"] | 0;
    g.duracaoMs = doc["duracao_ms"] | 0;
    g.lidoEm = ultimoContato;
  }

  // faixa nova só entra junto com a capa (ou com "sem_capa")
  const char* capa = doc["capa"] | "";
  if (ativa && id != idComCapa) {
    if (*capa || (doc["sem_capa"] | false)) {
      size_t n = 0;
      if (*capa && jpegRecebido &&
          mbedtls_base64_decode(jpegRecebido, TAMANHO_MAX_JPEG, &n, (const uint8_t*)capa, strlen(capa)) != 0) n = 0;
      tamanhoRecebido = n;
      pendente = {id, doc["titulo"] | "", doc["artista"] | "", doc["album"] | "", g.duracaoMs};
      temPendente = true;
      idComCapa = id;
    } else {
      resposta["capa"] = true;   // pede para o PC reenviar com a capa
    }
  }
  if (comando.length()) {
    resposta["comando"] = comando;
    comando = "";
  }
}

String receber(const String& corpo) {
  JsonDocument doc, resposta;
  const char* erro = nullptr;
  if (ajustes.fonte != Fonte::PC) erro = "a tela está no modo Spotify: escolha \"PC\" na página da tela";
  else if (deserializeJson(doc, corpo)) erro = "JSON inválido";
  resposta["ok"] = !erro;
  if (erro) resposta["erro"] = erro;
  else atualizar(doc, resposta);
  String s;
  serializeJson(resposta, s);
  return s;
}

bool pegarFaixaNova(FaixaNova& f) {
  Trava t;
  if (!temPendente) return false;
  temPendente = false;
  f = pendente;
  if (tamanhoRecebido && jpegTarefa) {
    memcpy(jpegTarefa, jpegRecebido, tamanhoRecebido);
    f.jpeg = jpegTarefa;
    f.tamanhoJpeg = tamanhoRecebido;
  }
  return true;
}

void verificarContato() {
  Trava t;
  if (g.conexao == Conexao::Conectado && millis() - ultimoContato > SEM_CONTATO_MS) {
    g.ativa = g.tocando = false;
    idComCapa = "";   // quando o programa voltar, pede a capa de novo
  }
}

void enviarComando(const String& acao) {
  Trava t;
  comando = acao;
}

bool programaAberto() {
  Trava t;
  return g.conexao == Conexao::Conectado && millis() - ultimoContato < SEM_CONTATO_MS;
}

}  // namespace pc
