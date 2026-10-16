#include "letra.h"

#include <ArduinoJson.h>
#include <HTTPClient.h>
#include <NetworkClientSecure.h>
#include <esp_heap_caps.h>

#include <algorithm>

namespace {

// JSON da letra na PSRAM
struct AlocadorPsram : ArduinoJson::Allocator {
  void* allocate(size_t n) override { return heap_caps_malloc(n, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT); }
  void deallocate(void* p) override { heap_caps_free(p); }
  void* reallocate(void* p, size_t n) override { return heap_caps_realloc(p, n, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT); }
};
AlocadorPsram alocador;

enum class Achado { Nada, Letra, Instrumental };

// Formato LRC: "[01:23.45] frase". Uma linha pode ter vários tempos.
void lerLrc(const char* texto, std::vector<LinhaLetra>& saida) {
  const char* p = texto;
  while (*p) {
    const char* fim = strchr(p, '\n');
    if (!fim) fim = p + strlen(p);

    std::vector<uint32_t> tempos;
    const char* q = p;
    int minutos, lidos = 0;
    float seg;
    while (q < fim && sscanf(q, "[%d:%f]%n", &minutos, &seg, &lidos) == 2 && lidos > 0) {
      tempos.push_back((uint32_t)(minutos * 60000 + seg * 1000));
      q += lidos;
      lidos = 0;
    }
    if (!tempos.empty()) {
      String frase;
      frase.concat(q, fim - q);
      frase.trim();
      for (uint32_t t : tempos) saida.push_back({t, frase});
    }
    p = *fim ? fim + 1 : fim;
  }
  std::sort(saida.begin(), saida.end(), [](const LinhaLetra& a, const LinhaLetra& b) { return a.ms < b.ms; });
}

// Tira "(feat. ...)", "- Remastered" e parecidos, que atrapalham a busca.
String limparTitulo(String t) {
  String minusc = t;
  minusc.toLowerCase();
  int abre = minusc.indexOf(" (feat");
  if (abre < 0) abre = minusc.indexOf(" (with");
  if (abre >= 0) {
    t = t.substring(0, abre);
    minusc = minusc.substring(0, abre);
  }
  int traco = minusc.indexOf(" - ");
  if (traco >= 0) {
    String resto = minusc.substring(traco);
    for (const char* palavra : {"remaster", "live", "ao vivo", "version", "versão", "edit", "mono", "stereo"}) {
      if (resto.indexOf(palavra) >= 0) {
        t = t.substring(0, traco);
        break;
      }
    }
  }
  t.trim();
  return t;
}

Achado interpretar(JsonVariantConst item, std::vector<LinhaLetra>& linhas) {
  if (item["instrumental"] | false) return Achado::Instrumental;
  const char* lrc = item["syncedLyrics"] | "";
  if (*lrc) lerLrc(lrc, linhas);
  return linhas.empty() ? Achado::Nada : Achado::Letra;
}

// Na lista do /api/search, pega a letra com a duração mais parecida (até 15 s de diferença).
Achado escolherDaLista(JsonArrayConst itens, uint32_t duracaoS, std::vector<LinhaLetra>& linhas) {
  JsonVariantConst melhor;
  long menorDiferenca = 16;
  bool instrumental = false;
  for (JsonVariantConst item : itens) {
    if (item["instrumental"] | false) instrumental = true;
    if (!*(item["syncedLyrics"] | "")) continue;
    long diferenca = labs((long)(item["duration"] | 0.0f) - (long)duracaoS);
    if (diferenca < menorDiferenca) {
      menorDiferenca = diferenca;
      melhor = item;
    }
  }
  if (!melhor.isNull() && interpretar(melhor, linhas) == Achado::Letra) return Achado::Letra;
  return instrumental ? Achado::Instrumental : Achado::Nada;
}

// GET no LRCLIB. A resposta é lida inteira e filtrada para economizar memória.
Achado consultar(const String& url, uint32_t duracaoS, std::vector<LinhaLetra>& linhas) {
  NetworkClientSecure cliente;
  cliente.useBuiltinCACertBundle();
  HTTPClient http;
  http.setTimeout(15000);   // o LRCLIB pode demorar quando não tem a música em cache
  http.setConnectTimeout(10000);
  http.setUserAgent("tela-musica-esp32");
  if (!http.begin(cliente, url)) return Achado::Nada;
  int codigo = http.GET();
  String resposta = codigo == 200 ? http.getString() : String();
  http.end();
  Serial.printf("[letra] %d %s\n", codigo, url.c_str());
  if (codigo != 200) return Achado::Nada;

  bool lista = url.indexOf("/search") >= 0;
  JsonDocument filtro;
  JsonObject campos = lista ? filtro[0].to<JsonObject>() : filtro.to<JsonObject>();
  for (const char* c : {"syncedLyrics", "instrumental", "duration"}) campos[c] = true;

  JsonDocument doc(&alocador);
  if (deserializeJson(doc, resposta, DeserializationOption::Filter(filtro))) return Achado::Nada;
  return lista ? escolherDaLista(doc.as<JsonArrayConst>(), duracaoS, linhas) : interpretar(doc.as<JsonVariantConst>(), linhas);
}

}  // namespace

ResultadoLetra buscarLetra(const String& titulo, const String& artista, const String& album, uint32_t duracaoS) {
  ResultadoLetra r;
  String nomes[] = {titulo, limparTitulo(titulo)};
  for (int i = 0; i < (nomes[1] == titulo ? 1 : 2); i++) {
    const String& nome = nomes[i];
    String n = codificarUrl(nome), a = codificarUrl(artista);
    // da busca mais exata para a mais solta
    String urls[] = {
      "https://lrclib.net/api/get?track_name=" + n + "&artist_name=" + a + "&album_name=" + codificarUrl(album) +
          "&duration=" + String(duracaoS),
      "https://lrclib.net/api/search?track_name=" + n + "&artist_name=" + a,
      "https://lrclib.net/api/search?q=" + codificarUrl(nome + " " + artista),
    };
    for (const String& url : urls) {
      Achado achado = consultar(url, duracaoS, r.linhas);
      if (achado == Achado::Letra) return r;
      if (achado == Achado::Instrumental) {
        r.aviso = "instrumental";
        return r;
      }
    }
  }
  r.aviso = "letra não encontrada";
  return r;
}
