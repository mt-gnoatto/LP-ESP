#include "desenho.h"

#include <time.h>

#include "capa.h"
#include "config.h"
#include "estado.h"
#include "tela.h"

namespace {

LGFX tela;
LGFX_Sprite quadro(&tela);   // montado na memória e enviado inteiro para a tela
bool quadroPronto = false;

constexpr int W = 240;
constexpr int H = 320;
constexpr float DIST = 260.0f;         // distância da "câmera"
constexpr float CAPA_L = 128.0f;       // tamanho da capa no espaço 3D
constexpr float CAPA_A = 128.0f;
constexpr float CX = 120.0f;
constexpr int ESPESSURA = 7;           // espessura da borda da capa
constexpr float VELOCIDADE_GIRO = 1.4f;   // radianos por segundo (uma volta a cada ~4,5 s)
constexpr int NUM_BARRAS = 40;
constexpr int LARGURA_TEXTO = 224;

// capa e textos que estão na tela agora
uint8_t *texR, *texG, *texB;
uint8_t corR = 56, corG = 230, corB = 255;
String titulo = "Aguardando música";
String artista = "";
bool temFaixa = false;
float rolTitulo = 0, rolArtista = 0;
uint32_t inicioRolagem = 0;

// troca de música (a capa gira até ficar de lado, troca e volta)
bool emTransicao = false, trocou = false, naFila = false;
uint32_t inicioTransicao = 0;

// letra
String letraL1, letraL2, letraProxima, letraAviso;
uint32_t letraMudou = 0;
uint32_t versaoVista = 0xFFFFFFFF;
int indiceVisto = -2;

// barras (enfeite, não seguem o som)
float barras[NUM_BARRAS];
float alvoBarras[NUM_BARRAS];

uint32_t ultimoTocando = 0;
uint8_t brilhoAtual = 0;

inline int imin(int a, int b) { return a < b ? a : b; }
inline int imax(int a, int b) { return a > b ? a : b; }
inline uint8_t u8(float v) { return v <= 0 ? 0 : (v >= 255 ? 255 : (uint8_t)v); }

uint16_t corDestaque(float f = 1.0f) { return quadro.color565(u8(corR * f), u8(corG * f), u8(corB * f)); }

// capa 3D
// Desenha um plano girando no eixo vertical, coluna por coluna, com perspectiva.
// tipo 0 = frente, 1 = verso (espelhado), 2 = camada da borda
void desenharPlano(float c, float sn, float ox, float oz, int tipo, float cy, float sombra, float theta) {
  const float meio = CAPA_L / 2;
  float xa = CX + (ox - meio * c) * DIST / (DIST + oz - meio * sn);
  float xb = CX + (ox + meio * c) * DIST / (DIST + oz + meio * sn);
  int x0 = imax(0, (int)floorf(fminf(xa, xb)));
  int x1 = imin(W - 1, (int)ceilf(fmaxf(xa, xb)));
  float faixaBrilho = 0.5f + sinf(theta) * 0.9f;
  uint16_t corBorda = corDestaque();
  uint16_t corCamada = corDestaque(sombra);

  for (int px = x0; px <= x1; px++) {
    float sc = px + 0.5f - CX;
    float den = c * DIST - sc * sn;
    if (fabsf(den) < 1e-4f) continue;
    float t = (sc * (DIST + oz) - ox * DIST) / den;
    if (t < -meio || t > meio) continue;
    float z = DIST + oz + t * sn;
    if (z <= 1) continue;
    float hh = CAPA_A / 2 * DIST / z;
    float yT = cy - hh;
    float u = (t + meio) / CAPA_L;
    if (tipo == 1) u = 1 - u;
    int tx = imin(TEX - 1, imax(0, (int)(u * TEX)));
    int y0 = imax(0, (int)ceilf(yT));
    int y1 = imin(H - 1, (int)floorf(cy + hh));
    if (y1 < y0) continue;

    if (tipo == 2) {
      quadro.drawFastVLine(px, y0, y1 - y0 + 1, corCamada);
      continue;
    }
    float soma = fmaxf(0, 1 - fabsf(u - faixaBrilho) * 5) * 70;   // reflexo de luz passando
    bool colunaBorda = (px == x0 || px == x1);
    for (int y = y0; y <= y1; y++) {
      if (colunaBorda || y == y0 || y == y1) {
        quadro.drawPixel(px, y, corBorda);
        continue;
      }
      int ty = imin(TEX - 1, imax(0, (int)((y + 0.5f - yT) / (2 * hh) * TEX)));
      int i = ty * TEX + tx;
      quadro.drawPixel(px, y, quadro.color565(u8(texR[i] * sombra + soma), u8(texG[i] * sombra + soma),
                                              u8(texB[i] * sombra + soma)));
    }
  }
}

void desenharCapa(float theta, float cy) {
  float c = cosf(theta), sn = sinf(theta);
  float sombraFrente = 0.55f + 0.45f * fabsf(c);
  int camadas = imax(1, (int)roundf(ESPESSURA * 1.5f));
  for (int j = 0; j <= camadas; j++) {
    float f = (float)j / camadas;
    float a = (c >= 0) ? (ESPESSURA / 2.0f - f * ESPESSURA) : (-ESPESSURA / 2.0f + f * ESPESSURA);
    int tipo = (j == camadas) ? (c >= 0 ? 0 : 1) : 2;
    float sombra = (j == camadas) ? sombraFrente : (0.45f + 0.55f * f);
    desenharPlano(c, sn, -sn * a, c * a, tipo, cy, sombra, theta);
  }
}

// troca de música
void aplicarTroca() {
  {
    Trava t;
    memcpy(texR, g.novR, TEX_PIXELS);
    memcpy(texG, g.novG, TEX_PIXELS);
    memcpy(texB, g.novB, TEX_PIXELS);
    corR = g.novaCor[0];
    corG = g.novaCor[1];
    corB = g.novaCor[2];
    titulo = g.novoTitulo;
    artista = g.novoArtista;
  }
  rolTitulo = rolArtista = 0;
  inicioRolagem = millis();
  trocou = true;
}

void iniciarTransicao() {
  if (emTransicao) {
    if (trocou) naFila = true;   // chegou outra música depois da troca: gira de novo no fim
    return;
  }
  emTransicao = true;
  trocou = false;
  inicioTransicao = millis();
}

float anguloTransicao() {
  if (!emTransicao) return 0;
  float p = (millis() - inicioTransicao) / 520.0f;
  if (p >= 1) {
    if (!trocou) aplicarTroca();
    emTransicao = false;
    if (naFila) {
      naFila = false;
      iniciarTransicao();
    }
    return 0;
  }
  float e = p < 0.5f ? p * 2 : (p - 0.5f) * 2;
  e = e * e * (3 - 2 * e);
  if (p < 0.5f) return e * PI / 2;
  if (!trocou) aplicarTroca();
  return -PI / 2 + e * PI / 2;
}

// textos
// remove o último caractere sem quebrar acentos (UTF-8)
void removerUltimoCaractere(String& s) {
  int i = s.length() - 1;
  while (i > 0 && (((uint8_t)s[i]) & 0xC0) == 0x80) i--;
  s.remove(i);
}

// corta o texto com "..." até caber na largura (com a fonte já escolhida)
String cortarParaCaber(String s, int largura) {
  if (quadro.textWidth(s.c_str()) <= largura) return s;
  while (s.length() > 0 && quadro.textWidth((s + "...").c_str()) > largura) removerUltimoCaractere(s);
  s.trim();
  return s + "...";
}

// linha centralizada; se não couber, rola de lado
void linhaTexto(const String& s, int y, uint16_t cor, const lgfx::IFont* fonte, float& rolagem) {
  quadro.setFont(fonte);
  quadro.setTextColor(cor);
  int largura = quadro.textWidth(s.c_str());
  if (largura <= LARGURA_TEXTO) {
    quadro.setTextDatum(top_center);
    quadro.drawString(s.c_str(), W / 2, y);
    return;
  }
  const int xIni = (W - LARGURA_TEXTO) / 2;
  int passo = largura + 40;
  int desloc = ((int)rolagem) % passo;
  quadro.setClipRect(xIni, y, LARGURA_TEXTO, quadro.fontHeight() + 2);
  quadro.setTextDatum(top_left);
  quadro.drawString(s.c_str(), xIni - desloc, y);
  quadro.drawString(s.c_str(), xIni - desloc + passo, y);
  quadro.clearClipRect();
  if (millis() - inicioRolagem > 2000) rolagem += 0.8f;
}

// letra
void prepararLetra(const String& atual, const String& proxima, const String& aviso) {
  letraAviso = aviso;
  letraL1 = "";
  letraL2 = "";
  quadro.setFont(&fonts::efontJA_14_b);
  if (quadro.textWidth(atual.c_str()) <= LARGURA_TEXTO) {
    letraL1 = atual;
  } else {
    // quebra em até 2 linhas, palavra por palavra
    String linha;
    int numLinha = 0, ini = 0, n = atual.length();
    while (ini < n) {
      int fim = atual.indexOf(' ', ini);
      if (fim < 0) fim = n;
      String palavra = atual.substring(ini, fim);
      ini = fim + 1;
      if (palavra.isEmpty()) continue;
      String teste = linha.length() ? linha + " " + palavra : palavra;
      if (numLinha == 0 && linha.length() && quadro.textWidth(teste.c_str()) > LARGURA_TEXTO) {
        letraL1 = linha;
        numLinha = 1;
        linha = palavra;
      } else {
        linha = teste;
      }
    }
    if (numLinha == 0) letraL1 = cortarParaCaber(linha, LARGURA_TEXTO);
    else letraL2 = cortarParaCaber(linha, LARGURA_TEXTO);
  }
  quadro.setFont(&fonts::efontJA_12);
  letraProxima = cortarParaCaber(proxima, LARGURA_TEXTO);
  letraMudou = millis();
}

void desenharLetra(int y) {
  quadro.setTextDatum(top_center);
  if (letraAviso.length()) {
    quadro.setFont(&fonts::efontJA_12);
    quadro.setTextColor(quadro.color565(110, 105, 135));
    quadro.drawString(letraAviso.c_str(), W / 2, y + 12);
    return;
  }
  float p = fminf(1.0f, (millis() - letraMudou) / 250.0f);   // a linha nova entra subindo
  int desloc = (int)((1 - p) * (1 - p) * 10);
  quadro.setFont(&fonts::efontJA_14_b);
  quadro.setTextColor(quadro.color565(255, 236, 210));
  if (letraL1.length()) quadro.drawString(letraL1.c_str(), W / 2, y + desloc);
  if (letraL2.length()) quadro.drawString(letraL2.c_str(), W / 2, y + 17 + desloc);
  quadro.setFont(&fonts::efontJA_12);
  quadro.setTextColor(quadro.color565(120, 110, 150));
  int yProx = letraL2.length() ? y + 36 : y + 20;
  if (letraProxima.length()) quadro.drawString(letraProxima.c_str(), W / 2, yProx + desloc);
}

// barras e progresso
void desenharBarras(float t, bool tocando) {
  const int largura = 6, base = 304, alturaMax = 30;
  for (int b = 0; b < NUM_BARRAS; b++) {
    if (!tocando) {
      alvoBarras[b] = 0;
    } else if (random(100) < 12) {
      alvoBarras[b] = (0.25f + 0.75f * random(1000) / 1000.0f) * alturaMax * (0.55f + 0.45f * sinf(b * 0.35f + t * 1.7f));
    }
    barras[b] += (alvoBarras[b] - barras[b]) * 0.25f;
    int h = (int)barras[b];
    if (h < 1 && tocando) h = 1;
    for (int y = base - h; y < base; y++) {
      float f = (base - y) / (float)alturaMax;
      float esc = 0.45f + 0.55f * f, claro = f * f * 0.35f;
      quadro.drawFastHLine(b * largura, y, largura - 1,
                           quadro.color565(u8(corR * esc + 255 * claro), u8(corG * esc + 255 * claro), u8(corB * esc + 255 * claro)));
    }
  }
}

String formatarTempo(uint32_t ms) {
  uint32_t s = ms / 1000;
  char buf[16];
  snprintf(buf, sizeof(buf), "%u:%02u", (unsigned)(s / 60), (unsigned)(s % 60));
  return String(buf);
}

void desenharProgresso(uint32_t pos, uint32_t dur, bool tocando) {
  if (dur < 1000) return;
  const int y = 313, xIni = 44, xFim = 196;
  quadro.setFont(&fonts::Font0);
  quadro.setTextColor(quadro.color565(150, 150, 165));
  quadro.setTextDatum(middle_left);
  quadro.drawString(formatarTempo(pos).c_str(), 14, y);
  quadro.setTextDatum(middle_right);
  quadro.drawString(formatarTempo(dur).c_str(), 236, y);

  if (!tocando) {   // ícone de pausa
    uint16_t c = quadro.color565(150, 150, 165);
    quadro.fillRect(4, y - 4, 2, 8, c);
    quadro.fillRect(8, y - 4, 2, 8, c);
  }
  float esc = tocando ? 1.0f : 0.5f;
  quadro.fillRect(xIni, y - 1, xFim - xIni, 3, quadro.color565(40, 40, 52));
  int preenchido = (int)((xFim - xIni) * (pos / (float)dur));
  if (preenchido > 0) quadro.fillRect(xIni, y - 1, preenchido, 3, corDestaque(esc));
  quadro.fillCircle(xIni + preenchido, y, 3, quadro.color565(u8(255 * esc), u8(255 * esc), u8(255 * esc)));
}

// telas
void telaMusica(uint32_t pos, uint32_t dur, bool tocando, Conexao con) {
  float t = millis() / 1000.0f;
  float theta = fmodf(t * VELOCIDADE_GIRO, 2 * PI) + anguloTransicao();
  bool comLetra = ajustes.letra && temFaixa;
  // a capa sobe quando tem letra e desce quando não tem barras, para aproveitar o espaço
  float centro = comLetra ? (ajustes.barras ? 138 : 146) : (ajustes.barras ? 158 : 172);
  float cy = centro + sinf(t * 2) * 3;

  quadro.fillScreen(TFT_BLACK);
  desenharCapa(theta, cy);
  if (ajustes.barras) desenharBarras(t, tocando);
  if (comLetra) desenharLetra(ajustes.barras ? 224 : 240);

  quadro.drawFastHLine(12, 18, 216, corDestaque(0.35f));
  linhaTexto(titulo, 24, corDestaque(), &fonts::efontJA_16_b, rolTitulo);
  String linha2 = artista;
  if (!temFaixa) {
    if (ajustes.fonte == Fonte::PC) linha2 = "nada tocando no PC";
    else linha2 = (con == Conexao::Conectando) ? "conectando ao Spotify..." : "nada tocando no Spotify";
  }
  linhaTexto(linha2, 44, quadro.color565(u8(corR * 0.55f + 110), u8(corG * 0.55f + 110), u8(corB * 0.55f + 110)),
             &fonts::efontJA_12, rolArtista);
  if (temFaixa) desenharProgresso(pos, dur, tocando);
  quadro.pushSprite(0, 0);
}

void telaRelogio() {
  static const char* dias[] = {"domingo", "segunda", "terça", "quarta", "quinta", "sexta", "sábado"};
  static const char* meses[] = {"janeiro", "fevereiro", "março", "abril", "maio", "junho", "julho",
                                "agosto", "setembro", "outubro", "novembro", "dezembro"};
  time_t agora = time(nullptr);
  struct tm info;
  localtime_r(&agora, &info);
  bool sincronizado = agora > 1700000000;

  quadro.fillScreen(TFT_BLACK);
  char hora[8];
  if (sincronizado) snprintf(hora, sizeof(hora), "%02d:%02d", info.tm_hour, info.tm_min);
  else strcpy(hora, "--:--");
  quadro.setTextDatum(middle_center);
  quadro.setFont(&fonts::Font7);
  quadro.setTextColor(corDestaque());
  quadro.drawString(hora, W / 2, 130);

  // linha dos segundos, crescendo ao longo do minuto
  const int largura = 150;
  float seg = sincronizado ? (info.tm_sec + (millis() % 1000) / 1000.0f) / 60.0f : 0;
  quadro.fillRect(W / 2 - largura / 2, 166, largura, 2, quadro.color565(40, 40, 52));
  quadro.fillRect(W / 2 - largura / 2, 166, (int)(largura * seg), 2, corDestaque());

  quadro.setFont(&fonts::efontJA_12);
  quadro.setTextColor(quadro.color565(180, 180, 196));
  if (sincronizado) {
    char data[48];
    snprintf(data, sizeof(data), "%s, %d de %s", dias[info.tm_wday], info.tm_mday, meses[info.tm_mon]);
    quadro.drawString(data, W / 2, 186);
  } else {
    quadro.drawString("acertando o relógio...", W / 2, 186);
  }
  quadro.pushSprite(0, 0);
}

void telaTexto(const char* l1, const char* l2, const char* l3) {
  quadro.fillScreen(TFT_BLACK);
  quadro.setTextDatum(middle_center);
  quadro.setFont(&fonts::efontJA_16_b);
  quadro.setTextColor(quadro.color565(255, 138, 60));
  quadro.drawString(l1, W / 2, 128);
  quadro.setFont(&fonts::efontJA_12);
  quadro.setTextColor(quadro.color565(200, 200, 215));
  if (l2 && *l2) quadro.drawString(cortarParaCaber(l2, LARGURA_TEXTO).c_str(), W / 2, 156);
  quadro.setTextColor(quadro.color565(56, 230, 255));
  if (l3 && *l3) quadro.drawString(l3, W / 2, 178);
  quadro.pushSprite(0, 0);
}

}  // namespace

bool desenhoIniciar() {
  tela.init();
  tela.setRotation(0);
  tela.setBrightness(ajustes.brilho);
  brilhoAtual = ajustes.brilho;

  texR = alocaPsram(TEX_PIXELS);
  texG = alocaPsram(TEX_PIXELS);
  texB = alocaPsram(TEX_PIXELS);
  quadro.setColorDepth(16);
  quadro.setPsram(true);
  quadroPronto = texR && texG && texB && quadro.createSprite(W, H);
  if (!quadroPronto) {
    tela.fillScreen(TFT_BLACK);
    tela.setTextDatum(middle_center);
    tela.setTextColor(TFT_RED);
    tela.drawString("Sem memoria: confira a PSRAM", W / 2, H / 2);
    return false;
  }
  capaPadrao(texR, texG, texB, 0);
  for (int b = 0; b < NUM_BARRAS; b++) barras[b] = alvoBarras[b] = 0;
  ultimoTocando = millis();
  inicioRolagem = millis();
  return true;
}

void desenhoMensagem(const char* linha1, const char* linha2, const char* linha3) {
  if (quadroPronto) telaTexto(linha1, linha2, linha3);
}

void desenhoAtualizar() {
  if (!quadroPronto) return;
  uint32_t agora = millis();

  // copia o estado de uma vez para soltar a trava logo
  bool tocando, faixaPronta, letraNova = false;
  uint32_t pos, dur;
  Conexao con;
  String erro, atual, proxima, aviso;
  {
    Trava t;
    tocando = g.tocando;
    dur = g.duracaoMs;
    pos = g.progressoMs + (g.tocando ? agora - g.lidoEm : 0);   // conta o tempo entre as consultas
    if (dur && pos > dur) pos = dur;
    con = g.conexao;
    if (con == Conexao::Erro) erro = g.mensagemErro;
    faixaPronta = g.faixaPronta;
    g.faixaPronta = false;

    // linha da letra que deve estar na tela agora
    int indice = -1;
    uint32_t alvo = (uint32_t)max<int32_t>(0, (int32_t)pos + ajustes.adiantarLetraMs);
    int ini = 0, fim = (int)g.letra.size() - 1;
    while (ini <= fim) {
      int meio = (ini + fim) / 2;
      if (g.letra[meio].ms <= alvo) { indice = meio; ini = meio + 1; }
      else fim = meio - 1;
    }
    if (g.versaoLetra != versaoVista || indice != indiceVisto) {
      versaoVista = g.versaoLetra;
      indiceVisto = indice;
      letraNova = true;
      aviso = g.avisoLetra;
      if (indice >= 0) atual = g.letra[indice].texto;
      if (indice + 1 < (int)g.letra.size()) proxima = g.letra[indice + 1].texto;
    }
  }

  if (faixaPronta) {
    iniciarTransicao();
    temFaixa = true;
  }
  if (letraNova) prepararLetra(atual, proxima, aviso);

  // brilho pela metade depois de 10 min sem música
  if (tocando) ultimoTocando = agora;
  uint32_t semMusica = agora - ultimoTocando;
  uint8_t brilho = (semMusica > TEMPO_PARA_ESCURECER_MS) ? ajustes.brilho / 2 : ajustes.brilho;
  if (brilho < 8) brilho = 8;
  if (brilho != brilhoAtual) {
    tela.setBrightness(brilho);
    brilhoAtual = brilho;
  }

  // escolhe a tela
  String endereco = "http://" + enderecoIP;
  if (con == Conexao::SemConta && ajustes.fonte == Fonte::PC) {
    telaTexto("Abra o programa no PC", "TELA_IP no .env:", enderecoIP.c_str());
  } else if (con == Conexao::SemConta) {
    telaTexto("Conecte o Spotify", "abra no navegador:", endereco.c_str());
  } else if (con == Conexao::Erro && !temFaixa) {
    telaTexto("Erro no Spotify", erro.c_str(), endereco.c_str());
  } else if (semMusica > TEMPO_PARA_RELOGIO_MS && !emTransicao) {
    telaRelogio();
  } else {
    telaMusica(pos, dur, tocando, con);
  }
}
