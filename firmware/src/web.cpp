#include "web.h"

#include <Preferences.h>
#include <WebServer.h>

#include "config.h"
#include "estado.h"
#include "pc.h"
#include "spotify.h"

namespace {

WebServer servidor(80);
Preferences memoria;
String avisoPagina;   // mensagem mostrada no topo depois de uma ação

const char* ESTILO =
  "<style>"
  "body{font-family:system-ui,sans-serif;background:#111;color:#eee;margin:0;padding:16px;max-width:560px}"
  "h1{font-size:22px;margin:0 0 12px}h2{font-size:17px;margin:24px 0 8px;color:#8ee6ff}"
  ".caixa{background:#1c1c22;border-radius:10px;padding:14px;margin-bottom:12px}"
  ".aviso{background:#2b3a1f;border-radius:8px;padding:10px;margin-bottom:12px}"
  "a.botao,button{display:inline-block;margin:6px 8px 0 0;padding:10px 14px;border-radius:8px;border:0;"
  "background:#38e6ff;color:#06131a;text-decoration:none;font-weight:bold;font-size:15px;cursor:pointer}"
  ".secundario{background:#333!important;color:#eee!important}.nota{color:#999;font-size:13px}"
  "textarea{width:100%;box-sizing:border-box;height:70px;border-radius:8px;background:#0b0b0e;color:#eee;"
  "border:1px solid #444;padding:8px}"
  "code{background:#000;padding:2px 6px;border-radius:4px}"
  "input[type=range]{width:100%}ol{padding-left:20px}li{margin:6px 0}"
  "</style>";

String escaparHtml(const String& s) {
  String r;
  for (char c : s) {
    if (c == '<') r += "&lt;";
    else if (c == '>') r += "&gt;";
    else if (c == '&') r += "&amp;";
    else if (c == '"') r += "&quot;";
    else r += c;
  }
  return r;
}

void voltarParaInicio() {
  servidor.sendHeader("Location", "/");
  servidor.send(303);
}

String botao(const String& texto, const String& link, bool destaque) {
  return "<a class='botao" + String(destaque ? "" : " secundario") + "' href='" + link + "'>" + texto + "</a>";
}

String ligaDesliga(const char* nome, const char* chave, bool ligado) {
  return "<p>" + String(nome) + ": <b>" + (ligado ? "ligado" : "desligado") + "</b></p>" +
         botao("Ligar", String("/ajuste?") + chave + "=1", false) + botao("Desligar", String("/ajuste?") + chave + "=0", false);
}

String controleDeslizante(const char* chave, int minimo, int maximo, int passo, int valor) {
  return "<form action='/ajuste'><input type='range' name='" + String(chave) + "' min='" + minimo + "' max='" + maximo +
         "' step='" + passo + "' value='" + valor + "' onchange='this.form.submit()'></form>";
}

void paginaInicial() {
  bool ativa, tocando;
  String titulo, artista, erro;
  Conexao con;
  {
    Trava t;
    ativa = g.ativa;
    tocando = g.tocando;
    titulo = g.novoTitulo;
    artista = g.novoArtista;
    con = g.conexao;
    erro = g.mensagemErro;
  }
  bool modoPc = ajustes.fonte == Fonte::PC;

  String s;
  s.reserve(6000);
  s += "<!doctype html><html><head><meta charset='utf-8'>"
       "<meta name='viewport' content='width=device-width,initial-scale=1'><title>Tela de música</title>";
  s += ESTILO;
  s += "</head><body><h1>Tela de música</h1>";
  if (avisoPagina.length()) {
    s += "<div class='aviso'>" + escaparHtml(avisoPagina) + "</div>";
    avisoPagina = "";
  }

  // origem da música
  s += "<h2>De onde vem a música</h2><div class='caixa'>";
  s += botao("Conta do Spotify", "/ajuste?fonte=spotify", !modoPc) + botao("Programa no PC", "/ajuste?fonte=pc", modoPc);
  if (modoPc) {
    s += "<p>Mostra o que toca neste PC, em qualquer player. Nenhuma conta é conectada.</p>";
    if (pc::programaAberto()) {
      s += "<p>Programa no PC: <b>conectado</b></p>";
    } else {
      s += "<p>Programa no PC: <b>não está rodando</b></p><ol>"
           "<li>No <code>.env</code>, coloque <code>TELA_IP=" + enderecoIP + "</code></li>"
           "<li>Instale uma vez: <code>py -m pip install -r pc/requirements.txt</code></li>"
           "<li>Rode e deixe aberto: <code>py pc/tela_pc.py</code></li></ol>";
    }
  } else if (!*SPOTIFY_CLIENT_ID || !*SPOTIFY_CLIENT_SECRET) {
    s += "<p>Faltam <code>SPOTIFY_CLIENT_ID</code> e <code>SPOTIFY_CLIENT_SECRET</code> no <code>.env</code>. "
         "Preencha e grave o firmware de novo, ou use o modo PC.</p>";
  } else if (con == Conexao::SemConta) {
    s += "<p>Nenhuma conta conectada.</p><ol>"
         "<li>O app no painel do Spotify precisa ter o Redirect URI <code>" SPOTIFY_REDIRECT_URI "</code></li>"
         "<li><a class='botao' target='_blank' href='" + spotify::linkAutorizacao() + "'>Entrar no Spotify</a></li>"
         "<li>Depois de aceitar, a página não vai carregar. Copie o endereço da barra do navegador e cole aqui:</li></ol>"
         "<form method='post' action='/spotify/codigo'><textarea name='endereco' required "
         "placeholder='http://127.0.0.1:8888/callback?code=...'></textarea>"
         "<button type='submit'>Conectar</button></form>";
  } else {
    s += String("<p>Conta: <b>") + (con == Conexao::Conectado ? "conectada" : con == Conexao::Erro ? "com erro" : "conectando...") + "</b></p>";
    if (con == Conexao::Erro) s += "<p>" + escaparHtml(erro) + "</p>";
    s += "<p class='nota'>A tela só lê a música atual e envia tocar, pausar e pular. "
         "Para revogar: Desconectar conta ou spotify.com/account/apps.</p>"
         "<form method='post' action='/spotify/desconectar' onsubmit=\"return confirm('Desconectar a conta?')\">"
         "<button class='secundario' type='submit'>Desconectar conta</button></form>";
  }
  s += "</div>";

  // música atual e controles
  if (con != Conexao::SemConta) {
    s += "<h2>Tocando agora</h2><div class='caixa'>";
    if (ativa) s += String("<p>") + (tocando ? "Tocando: " : "Pausado: ") + "<b>" + escaparHtml(titulo) + "</b><br>" + escaparHtml(artista) + "</p>";
    else s += "<p>Nada tocando no momento.</p>";
    s += botao("&#9198; Anterior", "/controle?acao=anterior", true) + botao("&#9199; Tocar/Pausar", "/controle?acao=tocar", true) +
         botao("&#9197; Próxima", "/controle?acao=proxima", true);
    s += String("<p class='nota'>") + (modoPc ? "Os controles agem no player do PC." : "Os controles precisam de Spotify Premium.") + "</p></div>";
  }

  // tela
  int pct = (ajustes.brilho * 100 + 127) / 255;
  s += "<h2>Tela</h2><div class='caixa'>";
  s += ligaDesliga("Letra sincronizada", "letra", ajustes.letra);
  s += "<p>Adiantar a letra: <b>" + String(ajustes.adiantarLetraMs / 1000.0f, 1) + " s</b><br>"
       "<span class='nota'>Letra atrasada? Aumente. Adiantada? Diminua.</span></p>";
  s += controleDeslizante("adiantar", -1000, 3000, 100, ajustes.adiantarLetraMs);
  s += ligaDesliga("Barras animadas", "barras", ajustes.barras);
  s += "<p>Brilho: <b>" + String(pct) + "%</b></p>" + controleDeslizante("brilho", 5, 100, 1, pct);
  s += "</div></body></html>";
  servidor.send(200, "text/html; charset=utf-8", s);
}

void receberCodigo() {
  String erro;
  if (spotify::conectarComEndereco(servidor.arg("endereco"), erro)) avisoPagina = "Conta do Spotify conectada!";
  else avisoPagina = "Não deu para conectar: " + erro;
  voltarParaInicio();
}

void desconectarConta() {
  spotify::desconectar();
  avisoPagina = "Conta desconectada.";
  voltarParaInicio();
}

void controlar() {
  String acao = servidor.arg("acao");
  if (ajustes.fonte == Fonte::PC) pc::enviarComando(acao);
  else if (acao == "anterior") spotify::enviarComando(spotify::Comando::Anterior);
  else if (acao == "proxima") spotify::enviarComando(spotify::Comando::Proxima);
  else if (acao == "tocar") spotify::enviarComando(spotify::Comando::TocarPausar);
  voltarParaInicio();
}

void trocarFonte(Fonte nova) {
  if (nova == ajustes.fonte) return;
  if (nova == Fonte::PC) pc::reiniciar();
  bool conectando = nova == Fonte::Spotify && spotify::temConta();
  {
    Trava t;
    g.ativa = g.tocando = false;
    g.conexao = conectando ? Conexao::Conectando : Conexao::SemConta;
  }
  ajustes.fonte = nova;
  memoria.putUChar("fonte", (uint8_t)nova);
}

void ajustar() {
  if (servidor.hasArg("fonte")) trocarFonte(servidor.arg("fonte") == "pc" ? Fonte::PC : Fonte::Spotify);
  if (servidor.hasArg("letra")) {
    ajustes.letra = servidor.arg("letra") == "1";
    memoria.putBool("letra", ajustes.letra);
  }
  if (servidor.hasArg("barras")) {
    ajustes.barras = servidor.arg("barras") == "1";
    memoria.putBool("barras", ajustes.barras);
  }
  if (servidor.hasArg("brilho")) {
    ajustes.brilho = constrain(servidor.arg("brilho").toInt(), 5, 100) * 255 / 100;
    memoria.putUChar("brilho", ajustes.brilho);
  }
  if (servidor.hasArg("adiantar")) {
    ajustes.adiantarLetraMs = constrain(servidor.arg("adiantar").toInt(), -1000, 3000);
    memoria.putShort("adiantar", ajustes.adiantarLetraMs);
  }
  voltarParaInicio();
}

}  // namespace

void webCarregarAjustes() {
  memoria.begin("tela", false);
  bool temChaves = *SPOTIFY_CLIENT_ID && *SPOTIFY_CLIENT_SECRET;   // sem as chaves, começa no modo PC
  ajustes.fonte = (Fonte)memoria.getUChar("fonte", (uint8_t)(temChaves ? Fonte::Spotify : Fonte::PC));
  ajustes.letra = memoria.getBool("letra", true);
  ajustes.barras = memoria.getBool("barras", false);
  ajustes.brilho = memoria.getUChar("brilho", 160);
  ajustes.adiantarLetraMs = memoria.getShort("adiantar", ajustes.adiantarLetraMs);
}

void webIniciar() {
  servidor.on("/", HTTP_GET, paginaInicial);
  servidor.on("/spotify/codigo", HTTP_POST, receberCodigo);
  servidor.on("/spotify/desconectar", HTTP_POST, desconectarConta);
  servidor.on("/controle", HTTP_GET, controlar);
  servidor.on("/ajuste", HTTP_GET, ajustar);
  servidor.on("/pc", HTTP_POST, []() { servidor.send(200, "application/json", pc::receber(servidor.arg("plain"))); });
  servidor.onNotFound(voltarParaInicio);
  servidor.begin();
}

void webAtender() {
  servidor.handleClient();
}
