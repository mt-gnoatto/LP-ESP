# Coloca o compilador do ESP32 no PATH.
# Algumas versões do pioarduino instalam o compilador em outra pasta e a compilação falha
# com "xtensa-esp32s3-elf-g++ not found". Este script procura nas pastas possíveis.
import os

Import("env")  # noqa: F821

nucleo = env.subst("$PROJECT_CORE_DIR")  # noqa: F821
exe = ".exe" if os.name == "nt" else ""
candidatas = [
    os.path.join(nucleo, "packages", "toolchain-xtensa-esp-elf"),
    os.path.join(nucleo, "packages", "xtensa-esp-elf"),
    os.path.join(nucleo, "tools", "toolchain-xtensa-esp-elf"),
]
arquivos = [
    ("bin", "xtensa-esp32s3-elf-g++" + exe),
    ("xtensa-esp-elf", "include", "stdint.h"),
    ("xtensa-esp-elf", "lib", "esp32s3", "no-rtti", "libc.a"),
]

escolhida = next((p for p in candidatas if all(os.path.isfile(os.path.join(p, *a)) for a in arquivos)), None)
if escolhida:
    env.PrependENVPath("PATH", os.path.join(escolhida, "bin"))  # noqa: F821
else:
    print("\n*** Compilador do ESP32 não encontrado. Apague estas pastas e compile de novo para reinstalar: ***")
    for p in candidatas:
        print(f"***   {p}")
