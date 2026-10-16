# Lê o .env da raiz do repositório e passa os valores para o código como #defines.
import os

Import("env")  # noqa: F821

OBRIGATORIAS = ["WIFI_NOME", "WIFI_SENHA"]
OPCIONAIS = ["SPOTIFY_CLIENT_ID", "SPOTIFY_CLIENT_SECRET", "SPOTIFY_REFRESH_TOKEN", "FUSO_HORARIO", "NOME_NA_REDE"]

projeto = env["PROJECT_DIR"]  # noqa: F821
arquivo = next((c for c in [os.path.join(projeto, "..", ".env"), os.path.join(projeto, ".env")] if os.path.isfile(c)), None)
if arquivo is None:
    print("\n*** Arquivo .env não encontrado. Copie o .env.exemplo para .env e preencha. ***\n")
    env.Exit(1)  # noqa: F821

valores = {}
with open(arquivo, encoding="utf-8") as f:
    for linha in f:
        chave, igual, valor = linha.strip().partition("=")
        if igual and not chave.startswith("#"):
            valores[chave.strip()] = valor.strip().strip("\"'")

faltando = [v for v in OBRIGATORIAS if not valores.get(v)]
if faltando:
    print(f"\n*** Faltando no .env: {', '.join(faltando)} ***\n")
    env.Exit(1)  # noqa: F821

usadas = OBRIGATORIAS + [v for v in OPCIONAIS if valores.get(v)]
env.Append(CPPDEFINES=[(v, env.StringifyMacro(valores[v])) for v in usadas])  # noqa: F821
