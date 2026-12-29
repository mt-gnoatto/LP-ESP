# Tela de música com ESP32-S3

Uma tela de mesa que mostra a música que está tocando: capa do álbum, título, artista, letra sincronizada e barra de progresso.

<p align="center">
  <img width="300" height="438" alt="demo" src="https://github.com/user-attachments/assets/47f4db39-1b10-4b41-a39d-d1f41cfd559b" />
</p>

Projeto pessoal para aprender a programar o ESP32, feito com uma placa de desenvolvimento e uma tela pronta, ligadas por jumpers.

## Como funciona

A música pode vir de duas fontes:

| Modo | Como funciona | Precisa de |
|---|---|---|
| **Conta do Spotify** | o ESP32 consulta a API do Spotify pelo Wi-Fi | conta **Premium** e um app no painel do Spotify |
| **Programa no PC** | o `pc/tela_pc.py` lê o que está tocando no Windows, em qualquer player, e envia para a tela | Windows 10/11 e Python |

A letra vem do [LRCLIB](https://lrclib.net), gratuito e sem cadastro.

O firmware é em C++ com o framework Arduino, compilado pelo PlatformIO. Usa as bibliotecas [LovyanGFX](https://github.com/lovyan03/LovyanGFX) (tela) e [ArduinoJson](https://arduinojson.org). A rede roda em um núcleo do ESP32 e o desenho no outro, para a animação não travar durante as consultas.

## Peças e ligação

- ESP32-S3 DevKitC-1 **N16R8** (precisa dos 8 MB de PSRAM)
- Tela TFT SPI 3,2" ILI9341, 240×320
- Protoboard e jumpers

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

## Como usar

### 1. Criar o `.env`

Copie o `.env.exemplo` para `.env` e preencha:

| Variável | Quando | Valor |
|---|---|---|
| `WIFI_NOME` e `WIFI_SENHA` | sempre | sua rede Wi-Fi, de 2,4 GHz |
| `SPOTIFY_CLIENT_ID` e `SPOTIFY_CLIENT_SECRET` | modo Spotify | veja abaixo |
| `TELA_IP` | modo PC | IP que aparece na tela (passo 4) |

Para conseguir os dados do Spotify:

1. Em [developer.spotify.com/dashboard](https://developer.spotify.com/dashboard), clique em **Create app**.
2. Em **Redirect URIs**, adicione `http://127.0.0.1:8888/callback`.
3. Marque **Web API** e salve.
4. Em **Settings**, copie o **Client ID** e o **Client secret**.

### 2. Gravar o firmware

1. Instale o [VS Code](https://code.visualstudio.com) e a extensão **pioarduino IDE** (ou **PlatformIO IDE**).
2. Abra a pasta `firmware`.
3. Ligue o ESP32 pela porta **USB** (não a COM) e clique em **Upload**. A primeira vez demora alguns minutos.

### 3. Escolher o modo

Ao ligar, a tela mostra o endereço da página de configuração, por exemplo `http://192.168.0.57`. Abra em um aparelho na mesma rede e escolha o modo. `http://tela.local` também costuma funcionar.

Na página também dá para controlar a música e ajustar a letra, as barras animadas e o brilho.

### 4. Conectar

**Modo Spotify**

1. Na página, clique em **Entrar no Spotify** e aceite.
2. O navegador vai abrir um endereço `http://127.0.0.1:8888/callback?code=...` e mostrar erro. Isso é esperado.
3. Copie esse endereço inteiro, cole na página da tela e clique em **Conectar**.

**Modo PC**

1. Instale o [Python](https://www.python.org/downloads/) 3.10 ou mais novo.
2. Coloque no `.env` o IP que aparece na tela, em `TELA_IP`. Se puder, reserve esse IP no roteador para ele não mudar.
3. Na raiz do projeto, instale as dependências e rode o programa:
   ```
   py -m pip install -r pc/requirements.txt
   py pc/tela_pc.py
   ```

Para usar só um player: `py pc/tela_pc.py --app spotify`.

## Estrutura

```
├── firmware/       código do ESP32 (PlatformIO)
│   ├── scripts/    leitura do .env na compilação
│   └── src/
├── pc/             programa do modo PC
└── .env.exemplo
```

## Limitações

- A troca de música leva até 2 s para aparecer no modo Spotify e até 1 s no modo PC.
- Podcasts e anúncios aparecem como "nada tocando".
- Nem toda música tem letra sincronizada no LRCLIB.
