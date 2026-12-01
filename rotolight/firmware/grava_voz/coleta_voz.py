#!/usr/bin/env python3
"""Coleta de áudio do microfone da ES3C40P (firmware grava_voz).

Uso:
  continuo:  python coleta_voz.py --continuo 60 saida.wav
             grava 60 s seguidos (para teste do microfone)
  dataset:   python coleta_voz.py --classe ligar --n 30 --dur 2.5 dados/
             grava N amostras da classe; Enter antes de cada uma
             (as amostras vão para dados/<classe>/<classe>_NNN.wav)

Requer pyserial. O firmware transmite PCM 16 kHz int16 em 2 canais idênticos
(L=R); este script guarda só o canal esquerdo (mono).
"""
import argparse, os, sys, time, wave, array

TAXA = 16000
PORTA = "/dev/ttyACM0"


def abre():
    import serial
    s = serial.Serial(PORTA, 921600, timeout=0.2)
    s.dtr = True
    s.write(b"X"); time.sleep(0.3); s.reset_input_buffer()
    return s


def grava(s, segundos):
    """Lê `segundos` de áudio; devolve array('h') mono."""
    precisa = int(segundos * TAXA) * 4          # 2 canais x 2 bytes
    s.reset_input_buffer(); s.write(b"S")
    dados = bytearray()
    limite = time.time() + segundos + 3
    while len(dados) < precisa and time.time() < limite:
        dados += s.read(precisa - len(dados))
    s.write(b"X"); time.sleep(0.1); s.reset_input_buffer()
    dados = dados[: len(dados) // 4 * 4]
    est = array.array("h"); est.frombytes(bytes(dados))
    return est[0::2]


def salva(caminho, mono):
    os.makedirs(os.path.dirname(caminho) or ".", exist_ok=True)
    with wave.open(caminho, "wb") as w:
        w.setnchannels(1); w.setsampwidth(2); w.setframerate(TAXA)
        w.writeframes(mono.tobytes())


def resumo(mono, janela=0.25):
    n = int(TAXA * janela)
    linhas = []
    for i in range(0, len(mono) - n + 1, n):
        bloco = mono[i:i + n]
        rms = (sum(x * x for x in bloco) / n) ** 0.5
        linhas.append(f"{i / TAXA:6.2f}s rms={rms:7.0f} " + "#" * min(60, int(rms / 50)))
    return "\n".join(linhas)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--continuo", type=float)
    ap.add_argument("--classe")
    ap.add_argument("--n", type=int, default=20)
    ap.add_argument("--dur", type=float, default=2.5)
    ap.add_argument("saida")
    a = ap.parse_args()
    s = abre()
    if a.continuo:
        mono = grava(s, a.continuo)
        salva(a.saida, mono)
        print(f"{len(mono) / TAXA:.1f} s gravados em {a.saida}")
        print(resumo(mono))
        return
    if not a.classe:
        sys.exit("informe --continuo ou --classe")
    pasta = os.path.join(a.saida, a.classe)
    os.makedirs(pasta, exist_ok=True)
    ini = len([f for f in os.listdir(pasta) if f.endswith(".wav")])
    for k in range(ini, ini + a.n):
        input(f"[{k + 1 - ini}/{a.n}] Enter e fale ({a.classe}) ... ")
        mono = grava(s, a.dur)
        pico = max(abs(x) for x in mono) if mono else 0
        salva(os.path.join(pasta, f"{a.classe}_{k:03d}.wav"), mono)
        print(f"   ok  pico={pico}{'  (BAIXO? fale mais perto)' if pico < 800 else ''}")


if __name__ == "__main__":
    main()
