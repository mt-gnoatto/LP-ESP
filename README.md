# Tela de música com ESP32-S3

Uma telinha de mesa que mostra a música que está tocando: capa do álbum girando em 3D, título, artista, letra sincronizada e barra de progresso. Sem música, vira relógio.

A música pode vir de duas fontes, escolhidas na página de configuração da tela:

| Modo | Como funciona | Precisa de |
|---|---|---|
| **Conta do Spotify** | o ESP32 consulta a API do Spotify pelo Wi-Fi. Funciona com a música tocando em qualquer aparelho. | app no painel do Spotify e conta **Premium** |
| **Programa no PC** | o `pc/tela_pc.py` lê o que está tocando no Windows e envia para a tela. Funciona com qualquer player (Spotify, YouTube Music, navegador). | Windows 10/11 e Python. **Não conecta nenhuma conta.** |

A letra vem do [LRCLIB](https://lrclib.net), gratuito e sem cadastro.

## Peças

| Peça | Observação |
|---|---|
| ESP32-S3 DevKitC-1 **N16R8** | precisa dos 8 MB de PSRAM |
| Tela TFT SPI 3,2" ILI9341, 240×320 | touch e leitor de SD não são usados |
| Protoboard e jumpers | |

## Ligação

| Tela | ESP32-S3 |
|---|---|
| VCC | 3V3 |
| GND | GND |
| CS | GPIO 10 |
| RESET | GPIO 8 |
| DC | GPIO 9 |
| SDI (MOSI) | GPIO 11 |
| SCK | GPIO 12 |
| LED | GPIO 14 |
| SDO (MISO) | GPIO 13 (opcional) |

Os pinos podem ser trocados em `firmware/src/config.h`.

## Passo a passo

### 1. Criar o `.env`

Copie o `.env.exemplo` para `.env`, na raiz do projeto, e preencha:

| Variável | Quando | Onde conseguir |
|---|---|---|
| `WIFI_NOME` e `WIFI_SENHA` | sempre | sua rede Wi-Fi (precisa ser de 2,4 GHz) |
| `SPOTIFY_CLIENT_ID` e `SPOTIFY_CLIENT_SECRET` | modo Spotify | painel do Spotify, veja abaixo |
| `TELA_IP` | modo PC | aparece na tela do ESP, veja o passo 4 |

**Client ID e Client secret do Spotify:**

1. Entre em [developer.spotify.com/dashboard](https://developer.spotify.com/dashboard) com a sua conta e clique em **Create app**.
2. Dê qualquer nome e descrição.
3. Em **Redirect URIs**, coloque exatamente `http://127.0.0.1:8888/callback` e clique em **Add**.
4. Em **Which API/SDKs are you planning to use?**, marque **Web API** e salve.
5. No app criado, abra **Settings**. Copie o **Client ID** e, em **View client secret**, o **Client secret**.

Se for usar só o modo PC, deixe as duas variáveis do Spotify em branco. A tela já começa no modo PC.

### 2. Gravar o firmware

1. Instale o [VS Code](https://code.visualstudio.com) e a extensão **pioarduino IDE** (ou **PlatformIO IDE**).
2. Abra a pasta `firmware` no VS Code.
3. Ligue o ESP32 pela porta **USB** (não a COM) e clique em **Upload** (seta na barra azul de baixo). Na primeira vez ele baixa o suporte ao ESP32, o que demora alguns minutos.

### 3. Abrir a página de configuração

Quando liga, a tela conecta no Wi-Fi e mostra o endereço da página, por exemplo `http://192.168.0.57`. Abra no navegador de um aparelho na mesma rede. `http://tela.local` também funciona na maioria das redes.

Na página, escolha **Conta do Spotify** ou **Programa no PC**.

### 4a. Modo Spotify: conectar a conta

1. Na página, clique em **Entrar no Spotify** e aceite.
2. O navegador vai tentar abrir `http://127.0.0.1:8888/callback?code=...` e mostrar erro. **É normal.**
3. Copie o endereço inteiro da barra do navegador, cole na página da tela e clique em **Conectar**.

O acesso fica salvo no ESP. A tela só lê a música atual e envia tocar, pausar e pular. Ela não vê senha, e-mail, playlists nem pagamento. Para revogar, use **Desconectar conta** na página ou [spotify.com/account/apps](https://www.spotify.com/account/apps).

### 4b. Modo PC: rodar o programa

1. Instale o [Python](https://www.python.org/downloads/) 3.10 ou mais novo.
2. Com o modo PC escolhido, a tela mostra **"Abra o programa no PC"** e o **IP** dela. Coloque esse IP no `.env`:
   ```
   TELA_IP=192.168.0.57
   ```
   O IP também aparece no monitor serial do PlatformIO e na lista de aparelhos do roteador. Para ele não mudar, reserve o IP para o ESP no roteador (reserva de DHCP).
3. Na raiz do projeto, instale as dependências (uma vez só):
   ```
   py -m pip install -r pc/requirements.txt
   ```
4. Rode e deixe a janela aberta:
   ```
   py pc/tela_pc.py
   ```

Se tiver mais de um player aberto, o programa usa o que está tocando, com preferência para o Spotify. Para usar só um: `py pc/tela_pc.py --app spotify`. Os botões de anterior, tocar/pausar e próxima da página agem no player do PC.

## Página de configuração

- escolher o modo (Spotify ou PC) e conectar a conta
- anterior, tocar/pausar e próxima
- ligar ou desligar a letra e as barras animadas
- adiantar ou atrasar a letra, se ela estiver fora de sincronia
- brilho

As escolhas ficam salvas no ESP.

## Estrutura

```
├── firmware/
│   ├── platformio.ini
│   ├── scripts/
│   │   ├── carregar_env.py      lê o .env na compilação
│   │   └── achar_compilador.py  acha o compilador do ESP32
│   └── src/
│       ├── main.cpp             inicialização
│       ├── config.h             pinos e tempos
│       ├── estado.h/.cpp        estado compartilhado entre os dois núcleos
│       ├── spotify.h/.cpp       conta do Spotify e tarefa de rede
│       ├── pc.h/.cpp            recebe os dados do programa do PC
│       ├── capa.h/.cpp          capa do álbum e cor de destaque
│       ├── letra.h/.cpp         letra sincronizada (LRCLIB)
│       ├── desenho.h/.cpp       tudo o que aparece na tela
│       ├── tela.h               configuração da tela
│       └── web.h/.cpp           página de configuração
├── pc/
│   ├── tela_pc.py               programa do modo PC
│   └── requirements.txt
├── .env.exemplo
└── README.md
```

## Problemas comuns

| Problema | Solução |
|---|---|
| `tela.local` não abre | use o IP. VPNs como o Tailscale e placas de rede virtuais atrapalham o `.local` no Windows. |
| O programa do PC não acha a tela | confira o `TELA_IP` no `.env` e se o modo PC está escolhido na página |
| Letra atrasada ou adiantada | ajuste **Adiantar a letra** na página |
| "Access is denied" na porta COM | feche o monitor serial antes de gravar |
| Cores trocadas ou imagem com ruído | veja os comentários em `firmware/src/tela.h` |

## Limitações

- No modo Spotify, a tela consulta a cada 2 s, então uma troca de música leva até 2 s para aparecer. No modo PC, até 1 s.
- Podcasts e anúncios aparecem como "nada tocando".
- As barras são só enfeite: não seguem o som.
- Nem toda música tem letra sincronizada no LRCLIB.
