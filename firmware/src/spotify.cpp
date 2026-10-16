#include "spotify.h"

#include <ArduinoJson.h>
#include <HTTPClient.h>
#include <NetworkClientSecure.h>
#include <Preferences.h>
#include <WiFi.h>
#include <base64.h>

#include "capa.h"
#include "config.h"
#include "estado.h"
#include "letra.h"
#include "pc.h"

namespace spotify {
namespace {

QueueHandle_t filaComandos = nullptr;
Preferences memoria;

// protegidos pela Trava
String refreshToken;
String accessToken;
uint32_t tokenValidoAte = 0;

uint8_t *prepR = nullptr, *prepG = nullptr, *prepB = nullptr;   // capa sendo preparada

struct Leitura {
  bool tocando = false;
  String id, titulo, artista, primeiroArtista, album, urlCapa;
  int larguraCapa = 300;
  uint32_t progressoMs = 0, duracaoMs = 0, lidoEm = 0;
};

void mudarConexao(Conexao c, const String& erro = "") {
  Trava t;
  g.conexao = c;
  g.mensagemErro = erro;
}

String tokenAtual() {
  Trava t;
  return accessToken;
}

// Login e renovação do token.
bool pedirToken(const String& corpo, String& erro) {
  NetworkClientSecure cliente;
  cliente.useBuiltinCACertBundle();
  HTTPClient http;
  http.setTimeout(8000);
  if (!http.begin(cliente, "https://accounts.spotify.com/api/token")) {
    erro = "não conectou em accounts.spotify.com";
    return false;
  }
  http.addHeader("Content-Type", "application/x-www-form-urlencoded");
  http.addHeader("Authorization", "Basic " + base64::encode(String(SPOTIFY_CLIENT_ID) + ":" + SPOTIFY_CLIENT_SECRET));
  int codigo = http.POST(corpo);
  String resposta = http.getString();
  http.end();

  JsonDocument doc;
  if (codigo != 200 || deserializeJson(doc, resposta)) {
    const char* descricao = doc["error_description"] | doc["error"] | "";
    erro = "Spotify recusou (HTTP " + String(codigo) + ") " + descricao;
    return false;
  }

  Trava t;
  accessToken = doc["access_token"].as<String>();
  tokenValidoAte = millis() + ((doc["expires_in"] | 3600) - 60) * 1000UL;   // renova 1 min antes
  const char* novoRefresh = doc["refresh_token"] | "";
  if (*novoRefresh) {
    refreshToken = novoRefresh;
    memoria.putString("refresh", refreshToken);
  }
  return true;
}

bool garantirToken(String& erro) {
  String rt;
  {
    Trava t;
    if (accessToken.length() && (int32_t)(tokenValidoAte - millis()) > 0) return true;
    rt = refreshToken;
  }
  if (rt.isEmpty()) {
    erro = "sem conta conectada";
    return false;
  }
  return pedirToken("grant_type=refresh_token&refresh_token=" + codificarUrl(rt), erro);
}

// GET da música atual. Devolve o código HTTP.
int consultarTocando(Leitura& l, uint32_t& esperarMs) {
  NetworkClientSecure cliente;
  cliente.useBuiltinCACertBundle();
  HTTPClient http;
  http.setTimeout(8000);
  if (!http.begin(cliente, "https://api.spotify.com/v1/me/player/currently-playing")) return -1;
  http.addHeader("Authorization", "Bearer " + tokenAtual());
  const char* cabecalhos[] = {"Retry-After"};
  http.collectHeaders(cabecalhos, 1);
  int codigo = http.GET();
  l.lidoEm = millis();   // marca antes de ler o corpo para não atrasar a letra

  if (codigo == 429) esperarMs = max(5, (int)http.header("Retry-After").toInt()) * 1000UL;
  if (codigo != 200) {
    http.end();
    return codigo;
  }

  JsonDocument filtro;
  filtro["is_playing"] = true;
  filtro["progress_ms"] = true;
  JsonObject f = filtro["item"].to<JsonObject>();
  for (const char* campo : {"id", "name", "duration_ms"}) f[campo] = true;
  f["artists"][0]["name"] = true;
  f["album"]["name"] = true;
  f["album"]["images"][0]["url"] = true;
  f["album"]["images"][0]["width"] = true;

  String resposta = http.getString();
  http.end();
  JsonDocument doc;
  if (deserializeJson(doc, resposta, DeserializationOption::Filter(filtro))) return -2;

  JsonObjectConst item = doc["item"];
  if (item.isNull()) return 204;   // podcast ou anúncio

  l.tocando = doc["is_playing"] | false;
  l.progressoMs = doc["progress_ms"] | 0;
  l.titulo = item["name"] | "";
  l.id = item["id"] | l.titulo.c_str();   // arquivo local não tem id
  l.duracaoMs = item["duration_ms"] | 0;
  l.album = item["album"]["name"] | "";
  for (JsonVariantConst a : item["artists"].as<JsonArrayConst>()) {
    if (l.artista.length()) l.artista += ", ";
    else l.primeiroArtista = a["name"] | "";
    l.artista += a["name"] | "";
  }
  // as imagens vêm da maior para a menor: fica com a menor que tenha pelo menos 128 px
  for (JsonVariantConst img : item["album"]["images"].as<JsonArrayConst>()) {
    int largura = img["width"] | 0;
    if (l.urlCapa.isEmpty() || largura >= TEX) {
      l.urlCapa = img["url"] | "";
      l.larguraCapa = largura > 0 ? largura : 300;
    }
  }
  return 200;
}

// Tocar/pausar e pular (precisa de Premium).
void executarComando(Comando c, bool tocandoAgora) {
  String erro;
  if (!garantirToken(erro)) return;
  const char* acao = c == Comando::Proxima ? "next" : c == Comando::Anterior ? "previous" : tocandoAgora ? "pause" : "play";
  NetworkClientSecure cliente;
  cliente.useBuiltinCACertBundle();
  HTTPClient http;
  http.setTimeout(8000);
  if (!http.begin(cliente, String("https://api.spotify.com/v1/me/player/") + acao)) return;
  http.addHeader("Authorization", "Bearer " + tokenAtual());
  int codigo = (c == Comando::TocarPausar) ? http.PUT("") : http.POST("");
  http.end();
  Serial.printf("Comando %s: HTTP %d\n", acao, codigo);
}

// Prepara a capa, manda a faixa para a tela e busca a letra.
void prepararFaixa(const Leitura& l, const uint8_t* jpeg = nullptr, size_t tamanhoJpeg = 0) {
  Serial.printf("Nova música: %s - %s\n", l.titulo.c_str(), l.artista.c_str());

  bool temCapa = jpeg ? decodificarCapa(jpeg, tamanhoJpeg, TEX, prepR, prepG, prepB)
                      : baixarCapa(l.urlCapa, l.larguraCapa, prepR, prepG, prepB);
  uint8_t cor[3] = {56, 230, 255};
  if (temCapa) corPredominante(prepR, prepG, prepB, cor);
  else capaPadrao(prepR, prepG, prepB, hashTexto(l.titulo));

  {
    Trava t;
    memcpy(g.novR, prepR, TEX_PIXELS);
    memcpy(g.novG, prepG, TEX_PIXELS);
    memcpy(g.novB, prepB, TEX_PIXELS);
    memcpy(g.novaCor, cor, 3);
    g.novoTitulo = l.titulo;
    g.novoArtista = l.artista;
    g.novoArtista.toUpperCase();
    g.faixaPronta = true;
    g.letra.clear();
    g.avisoLetra = "buscando letra...";
    g.versaoLetra++;
  }

  if (!ajustes.letra) return;
  ResultadoLetra r = buscarLetra(l.titulo, l.primeiroArtista, l.album, (l.duracaoMs + 500) / 1000);
  Trava t;
  if (g.idFaixa == l.id) {
    g.letra = std::move(r.linhas);
    g.avisoLetra = r.aviso;
    g.versaoLetra++;
  }
}

// Modo PC: os dados chegam pela página (pc.cpp); aqui só prepara cada faixa nova.
void passoModoPc() {
  pc::verificarContato();
  pc::FaixaNova f;
  if (pc::pegarFaixaNova(f)) {
    Leitura l;
    l.id = f.id;
    l.titulo = f.titulo;
    l.artista = f.artista;
    int virgula = f.artista.indexOf(", ");
    l.primeiroArtista = virgula > 0 ? f.artista.substring(0, virgula) : f.artista;
    l.album = f.album;
    l.duracaoMs = f.duracaoMs;
    prepararFaixa(l, f.jpeg, f.tamanhoJpeg);
  }
  vTaskDelay(pdMS_TO_TICKS(100));
}

// Espera o tempo pedido, mas acorda antes se chegar um comando.
void esperar(uint32_t ms) {
  Comando c;
  xQueuePeek(filaComandos, &c, pdMS_TO_TICKS(ms));
}

void tarefaRede(void*) {
  String ultimaPreparada;
  Fonte fonteVista = ajustes.fonte;
  for (;;) {
    if (ajustes.fonte != fonteVista) {
      fonteVista = ajustes.fonte;
      ultimaPreparada = "";
    }
    if (fonteVista == Fonte::PC) {
      passoModoPc();
      continue;
    }

    Comando comando;
    bool teveComando = false;
    while (xQueueReceive(filaComandos, &comando, 0) == pdTRUE) {
      bool tocandoAgora;
      { Trava t; tocandoAgora = g.tocando; }
      executarComando(comando, tocandoAgora);
      teveComando = true;
    }

    if (WiFi.status() != WL_CONNECTED) {
      vTaskDelay(pdMS_TO_TICKS(1000));
      continue;
    }
    if (!temConta()) {
      mudarConexao(Conexao::SemConta);
      esperar(1000);
      continue;
    }
    String erro;
    if (!garantirToken(erro)) {
      Serial.printf("Token: %s\n", erro.c_str());
      mudarConexao(Conexao::Erro, erro);
      esperar(15000);
      continue;
    }

    Leitura l;
    uint32_t intervalo = CONSULTA_PARADO_MS;
    int codigo = consultarTocando(l, intervalo);
    if (codigo == 200) {
      mudarConexao(Conexao::Conectado);
      {
        Trava t;
        g.ativa = true;
        g.tocando = l.tocando;
        g.idFaixa = l.id;
        g.progressoMs = l.progressoMs;
        g.duracaoMs = l.duracaoMs;
        g.lidoEm = l.lidoEm;
      }
      if (l.id != ultimaPreparada) {
        prepararFaixa(l);
        ultimaPreparada = l.id;
      }
      if (l.tocando) intervalo = CONSULTA_TOCANDO_MS;
    } else if (codigo == 204) {
      mudarConexao(Conexao::Conectado);
      Trava t;
      g.ativa = g.tocando = false;
    } else if (codigo == 401) {
      Trava t;
      accessToken = "";
      intervalo = 200;
    } else if (codigo != 429) {
      Serial.printf("Consulta ao Spotify falhou: %d\n", codigo);
      intervalo = 5000;
    }

    if (teveComando) intervalo = min(intervalo, (uint32_t)400);   // mostra logo o efeito do comando
    esperar(intervalo);
  }
}

}  // namespace

void iniciar() {
  filaComandos = xQueueCreate(4, sizeof(Comando));
  prepR = alocaPsram(TEX_PIXELS);
  prepG = alocaPsram(TEX_PIXELS);
  prepB = alocaPsram(TEX_PIXELS);

  memoria.begin("spotify", false);
  refreshToken = memoria.getString("refresh", SPOTIFY_REFRESH_TOKEN);
  if (refreshToken.length() && ajustes.fonte == Fonte::Spotify) mudarConexao(Conexao::Conectando);

  xTaskCreatePinnedToCore(tarefaRede, "rede", 16384, nullptr, 1, nullptr, 0);   // HTTPS precisa de pilha grande
}

bool temConta() {
  Trava t;
  return refreshToken.length() > 0;
}

String linkAutorizacao() {
  return String("https://accounts.spotify.com/authorize?client_id=") + SPOTIFY_CLIENT_ID +
         "&response_type=code&redirect_uri=" + codificarUrl(SPOTIFY_REDIRECT_URI) +
         "&scope=" + codificarUrl(SPOTIFY_ESCOPOS);
}

bool conectarComEndereco(const String& endereco, String& erro) {
  if (endereco.indexOf("error=") >= 0) {
    erro = "o acesso foi negado na página do Spotify";
    return false;
  }
  int ini = endereco.indexOf("code=");
  if (ini < 0) {
    erro = "não encontrei o \"code=\" no endereço colado";
    return false;
  }
  int fim = endereco.indexOf('&', ini);
  String codigo = endereco.substring(ini + 5, fim < 0 ? endereco.length() : fim);
  codigo.trim();

  mudarConexao(Conexao::Conectando);
  bool ok = pedirToken("grant_type=authorization_code&code=" + codificarUrl(codigo) +
                           "&redirect_uri=" + codificarUrl(SPOTIFY_REDIRECT_URI), erro);
  if (!ok) mudarConexao(temConta() ? Conexao::Conectando : Conexao::SemConta);
  return ok;
}

void desconectar() {
  memoria.remove("refresh");
  Trava t;
  refreshToken = accessToken = "";
  g.conexao = Conexao::SemConta;
  g.ativa = g.tocando = false;
}

void enviarComando(Comando c) {
  if (filaComandos) xQueueSend(filaComandos, &c, 0);
}

}  // namespace spotify
