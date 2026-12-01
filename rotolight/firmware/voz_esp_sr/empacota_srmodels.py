#!/usr/bin/env python3
"""Empacota modelos do ESP-SR em srmodels.bin (mesmo formato do pack_model.py
da Espressif, reescrito aqui para não executar código baixado).

Formato:
  u32 n_modelos
  por modelo: char[32] nome, u32 n_arquivos,
              por arquivo: char[32] nome, u32 início (absoluto), u32 tamanho
  depois, os dados de todos os arquivos concatenados na mesma ordem.
Uso: empacota_srmodels.py saida.bin pasta_modelo1 [pasta_modelo2 ...]
"""
import os, struct, sys


def nome32(s):
    b = s.encode("ascii")
    assert len(b) <= 32, s
    return b + b"\0" * (32 - len(b))


def main():
    saida, pastas = sys.argv[1], sys.argv[2:]
    modelos = []
    for p in pastas:
        arqs = []
        for raiz, _, files in os.walk(p):
            for f in files:
                with open(os.path.join(raiz, f), "rb") as h:
                    arqs.append((f, h.read()))
        modelos.append((os.path.basename(p.rstrip("/")), arqs))
    n_arq = sum(len(a) for _, a in modelos)
    cab = 4 + len(modelos) * (32 + 4) + n_arq * (32 + 4 + 4)
    out = struct.pack("<I", len(modelos)); dados = b""
    for nome, arqs in modelos:
        out += nome32(nome) + struct.pack("<I", len(arqs))
        for f, conteudo in arqs:
            out += nome32(f) + struct.pack("<II", cab + len(dados), len(conteudo))
            dados += conteudo
    assert len(out) == cab
    with open(saida, "wb") as h:
        h.write(out + dados)
    for nome, arqs in modelos:
        print(f"{nome}: {len(arqs)} arquivos, {sum(len(c) for _, c in arqs)/1e6:.2f} MB")
    print(f"{saida}: {(len(out) + len(dados))/1e6:.2f} MB")


if __name__ == "__main__":
    main()
