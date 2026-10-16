"""Envia para a tela a música que está tocando no Windows (modo PC, sem conta do Spotify).

Uso:
    py -m pip install -r pc/requirements.txt
    py pc/tela_pc.py

O IP da tela vem do TELA_IP no .env (ou use --endereco).
"""
import argparse
import asyncio
import base64
import hashlib
import io
import json
import time
import urllib.request
from datetime import datetime, timezone
from pathlib import Path

from PIL import Image
from winrt.windows.media.control import (
    GlobalSystemMediaTransportControlsSessionManager as Gerenciador,
    GlobalSystemMediaTransportControlsSessionPlaybackStatus as Situacao,
)
from winrt.windows.storage.streams import Buffer, InputStreamOptions

ARQUIVO_ENV = Path(__file__).resolve().parent.parent / ".env"


def ler_env():
    valores = {}
    if ARQUIVO_ENV.is_file():
        for linha in ARQUIVO_ENV.read_text(encoding="utf-8").splitlines():
            chave, igual, valor = linha.strip().partition("=")
            if igual and not chave.startswith("#"):
                valores[chave.strip()] = valor.strip().strip("\"'")
    return valores


def escolher_sessao(gerenciador, app):
    """Prefere o player que está tocando e, entre eles, o Spotify."""
    sessoes = [s for s in gerenciador.get_sessions() if not app or app.lower() in s.source_app_user_model_id.lower()]
    return max(
        sessoes,
        key=lambda s: (s.get_playback_info().playback_status == Situacao.PLAYING, "spotify" in s.source_app_user_model_id.lower()),
        default=None,
    )


def tempos_ms(sessao, tocando):
    """Posição e duração em ms. O Windows guarda a posição da última atualização, então soma o tempo desde então."""
    tl = sessao.get_timeline_properties()
    duracao = max((tl.end_time - tl.start_time).total_seconds(), 0)
    posicao = tl.position.total_seconds()
    if tocando:
        desde = (datetime.now(timezone.utc) - tl.last_updated_time).total_seconds()
        if 0 < desde < 6 * 3600:
            posicao += desde
    if duracao:
        posicao = min(posicao, duracao)
    return int(posicao * 1000), int(duracao * 1000)


async def ler_capa(props):
    """Capa recortada em quadrado, 128x128, em JPEG base64."""
    if not props.thumbnail:
        return None
    try:
        stream = await props.thumbnail.open_read_async()
        buf = Buffer(stream.size)
        await stream.read_async(buf, buf.capacity, InputStreamOptions.READ_AHEAD)
        img = Image.open(io.BytesIO(bytes(buf))).convert("RGB")
    except Exception:
        return None
    w, h = img.size
    lado = min(w, h)
    img = img.crop(((w - lado) // 2, (h - lado) // 2, (w + lado) // 2, (h + lado) // 2)).resize((128, 128), Image.LANCZOS)
    saida = io.BytesIO()
    img.save(saida, "JPEG", quality=90)
    return base64.b64encode(saida.getvalue()).decode("ascii")


def enviar(endereco, dados):
    pedido = urllib.request.Request(f"http://{endereco}/pc", json.dumps(dados).encode("utf-8"), {"Content-Type": "application/json"})
    with urllib.request.urlopen(pedido, timeout=5) as r:
        return json.loads(r.read())


async def executar_comando(sessao, comando):
    if comando == "proxima":
        await sessao.try_skip_next_async()
    elif comando == "anterior":
        await sessao.try_skip_previous_async()
    elif comando == "tocar":
        await sessao.try_toggle_play_pause_async()


async def principal(endereco, app):
    gerenciador = await Gerenciador.request_async()
    print(f"Enviando para http://{endereco} (Ctrl+C para sair)")
    capa_enviada = None   # faixa cuja capa a tela já tem
    ultima_faixa = None
    ultimo_aviso = ""

    while True:
        inicio = time.monotonic()
        sessao = escolher_sessao(gerenciador, app)
        dados = {"ativa": False}
        props = await sessao.try_get_media_properties_async() if sessao else None
        if props and props.title:
            tocando = sessao.get_playback_info().playback_status == Situacao.PLAYING
            faixa = f"{props.title}|{props.artist}|{props.album_title}"
            dados = {
                "ativa": True,
                "id": hashlib.sha1(faixa.encode("utf-8")).hexdigest()[:16],
                "titulo": props.title,
                "artista": props.artist,
                "album": props.album_title,
                "tocando": tocando,
            }
            if dados["id"] != capa_enviada:
                capa = await ler_capa(props)
                if capa:
                    dados["capa"] = capa
                else:
                    dados["sem_capa"] = True
            if dados["id"] != ultima_faixa:
                print(f"Tocando: {props.title} - {props.artist}")
                ultima_faixa = dados["id"]
            dados["progresso_ms"], dados["duracao_ms"] = tempos_ms(sessao, tocando)   # por último, para sair atualizado

        try:
            resposta = enviar(endereco, dados)
            aviso = None if resposta.get("ok") else f"A tela recusou: {resposta.get('erro')}"
        except Exception as e:
            resposta = {}
            aviso = f"Não consegui falar com a tela em {endereco} ({e}). Tentando de novo..."
        if aviso != ultimo_aviso:
            print(aviso or "Conectado à tela.")
            ultimo_aviso = aviso

        if resposta.get("ok"):
            if "capa" in dados or "sem_capa" in dados:
                capa_enviada = dados["id"]
            if resposta.get("capa"):   # a tela reiniciou: manda a capa de novo
                capa_enviada = None
            if resposta.get("comando") and sessao:
                await executar_comando(sessao, resposta["comando"])
                continue

        await asyncio.sleep(max(0.0, 1 - (time.monotonic() - inicio)))


def main():
    env = ler_env()
    padrao = env.get("TELA_IP") or f"{env.get('NOME_NA_REDE', 'tela')}.local"
    p = argparse.ArgumentParser(description="Envia para a tela a música que está tocando neste PC.")
    p.add_argument("--endereco", default=padrao, help=f"IP da tela (padrão: {padrao})")
    p.add_argument("--app", help="usar só este player, por exemplo: spotify")
    args = p.parse_args()
    try:
        asyncio.run(principal(args.endereco, args.app))
    except KeyboardInterrupt:
        pass


if __name__ == "__main__":
    main()
