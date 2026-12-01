#!/usr/bin/env python3
"""Treina o detector do comando de voz "OK, ESP. Ligar Rotolight." e exporta
para C (modelo_kws.h), para rodar no ESP32-S3 sem TensorFlow Lite.

Uso:  python treina_kws.py ~/rotolight_voz/dados  ../rotolight_s3/modelo_kws.h

Pastas esperadas em dados/: ligar/ (positivos), ruido/, outras/ (negativos;
outras/ é opcional, mas sem ela a fala comum pode disparar o comando).

Características (idênticas no firmware):
  16 kHz, janela de 2,0 s; quadros de 512 amostras (Hann), passo 320 -> 99
  quadros; FFT 512 -> potência -> 40 filtros mel (HTK, 20..7600 Hz) ->
  log(x + 1e-6) -> normaliza por média/desvio de cada filtro (do treino).
Rede: 3 convoluções 3x3 (stride 2, ReLU) + média global + densa(2), em float.
"""
import os, sys, glob, wave, random
import numpy as np

TAXA, JAN, QUADRO, PASSO, NMEL = 16000, 32000, 512, 320, 40
NQ = (JAN - QUADRO) // PASSO + 1                  # 99 quadros
F_MIN, F_MAX = 20.0, 7600.0
SEMENTE = 7
random.seed(SEMENTE); np.random.seed(SEMENTE)


# ---------------- características (espelhadas em C) -----------------------
def mel(f):  return 2595.0 * np.log10(1.0 + f / 700.0)
def imel(m): return 700.0 * (10 ** (m / 2595.0) - 1.0)

def banco_mel():
    nb = QUADRO // 2 + 1
    pts = imel(np.linspace(mel(F_MIN), mel(F_MAX), NMEL + 2))
    bins = np.floor((QUADRO + 1) * pts / TAXA).astype(int)
    M = np.zeros((NMEL, nb), np.float32)
    for m in range(1, NMEL + 1):
        a, b, c = bins[m - 1], bins[m], bins[m + 1]
        for k in range(a, b):
            if b > a: M[m - 1, k] = (k - a) / (b - a)
        for k in range(b, c):
            if c > b: M[m - 1, k] = (c - k) / (c - b)
    return M

MEL = banco_mel()
HANN = (0.5 - 0.5 * np.cos(2 * np.pi * np.arange(QUADRO) / QUADRO)).astype(np.float32)

def caracteristicas(x):
    """x: float32 em [-1,1], len JAN -> (NQ, NMEL) log-mel."""
    q = np.lib.stride_tricks.sliding_window_view(x, QUADRO)[::PASSO][:NQ] * HANN
    pot = np.abs(np.fft.rfft(q, QUADRO)) ** 2
    return np.log(pot @ MEL.T + 1e-6).astype(np.float32)


# ---------------- dados -----------------------------------------------------
def le(f):
    w = wave.open(f); a = np.frombuffer(w.readframes(w.getnframes()), np.int16)
    return a.astype(np.float32) / 32768.0

def trecho_fala(x):
    """início/fim aproximados da fala (energia em blocos de 50 ms)."""
    b = 800; e = np.array([np.sqrt(np.mean(x[i:i + b] ** 2)) for i in range(0, len(x) - b + 1, b)])
    lim = e.min() + 0.25 * (e.max() - e.min())
    at = np.where(e > lim)[0]
    return (at[0] * b, (at[-1] + 1) * b) if len(at) else (0, len(x))

def recorta(x, ini):
    y = np.zeros(JAN, np.float32); seg = x[max(0, ini):max(0, ini) + JAN]
    off = max(0, -ini); y[off:off + len(seg)] = seg[:JAN - off]
    return y

def aumenta(y, ruidos):
    y = y * 10 ** (np.random.uniform(-8, 6) / 20)
    if ruidos and random.random() < 0.7:
        r = random.choice(ruidos); i = random.randint(0, max(0, len(r) - JAN))
        rr = recorta(r, i) * 10 ** (np.random.uniform(-6, 6) / 20)
        y = y + rr
    return np.clip(y, -1, 1)

def monta(pasta, n_aum=12):
    pos = [le(f) for f in sorted(glob.glob(os.path.join(pasta, "ligar", "*.wav")))]
    rui = [le(f) for f in sorted(glob.glob(os.path.join(pasta, "ruido", "*.wav")))]
    out = [le(f) for f in sorted(glob.glob(os.path.join(pasta, "outras", "*.wav")))]
    print(f"ligar={len(pos)} ruido={len(rui)} outras={len(out)}")
    X, Y = [], []
    for x0 in pos:
      for vel in (0.92, 1.0, 1.08):                      # fala mais lenta / normal / mais rápida
        x = np.interp(np.arange(0, len(x0), vel), np.arange(len(x0)), x0).astype(np.float32)
        a, b = trecho_fala(x); dur = b - a
        for _ in range(n_aum):
            # fala inteira dentro da janela, terminando nos últimos ~0,6 s
            fim = random.randint(JAN - 9600, JAN - 800)
            X.append(aumenta(recorta(x, b - fim), rui)); Y.append(1)
        for _ in range(n_aum // 3):                      # metade da frase -> negativo
            corte = int(dur * random.uniform(0.3, 0.55))
            s = x[a:a + corte] if random.random() < 0.5 else x[b - corte:b]   # só o começo ou só o fim
            z = np.zeros(JAN, np.float32); p = random.randint(0, JAN - len(s)); z[p:p + len(s)] = s
            X.append(aumenta(z, rui)); Y.append(0)
    for x in rui:
        for _ in range(4):
            X.append(aumenta(recorta(x, random.randint(-8000, max(0, len(x) - JAN // 2))), rui)); Y.append(0)
    for x in out:                                       # fala comum: o negativo mais importante
        for _ in range(8):
            X.append(aumenta(recorta(x, random.randint(-8000, max(0, len(x) - JAN // 2))), rui)); Y.append(0)
    for _ in range(len(pos) * 3):                       # silêncio puro / muito baixo
        X.append(aumenta(np.random.normal(0, 3e-4, JAN).astype(np.float32), rui)); Y.append(0)
    F = np.stack([caracteristicas(x) for x in X]); Y = np.array(Y, np.int32)
    return F, Y, len(pos)


# ---------------- rede ------------------------------------------------------
def rede():
    import tensorflow as tf
    L = tf.keras.layers
    m = tf.keras.Sequential([
        L.Input((NQ, NMEL, 1)),
        L.Conv2D(24, 3, strides=2, padding="same", activation="relu"),
        L.Conv2D(48, 3, strides=2, padding="same", activation="relu"),
        L.Conv2D(64, 3, strides=2, padding="same", activation="relu"),
        L.GlobalAveragePooling2D(),
        L.Dropout(0.3),
        L.Dense(2, activation="softmax"),
    ])
    m.compile(optimizer="adam", loss="sparse_categorical_crossentropy", metrics=["accuracy"])
    return m


def arr_c(nome, a):
    a = np.asarray(a, np.float32).ravel()
    def lit(v):
        t = f"{v:.7g}"
        return t + ("f" if any(c in t for c in ".en") else ".0f")   # "1" -> "1.0f" (literal válido)
    linhas = ", ".join(lit(v) for v in a)
    return f"static const float {nome}[{a.size}] = {{ {linhas} }};\n"


def exporta(m, mu, sd, saida, info):
    convs = [l for l in m.layers if l.__class__.__name__ == "Conv2D"]
    dense = [l for l in m.layers if l.__class__.__name__ == "Dense"][0]
    h = ["// Gerado por treina_kws.py — NÃO editar à mão.\n",
         f"// {info}\n#pragma once\n",
         f"#define KWS_TAXA {TAXA}\n#define KWS_JAN {JAN}\n#define KWS_QUADRO {QUADRO}\n",
         f"#define KWS_PASSO {PASSO}\n#define KWS_NQ {NQ}\n#define KWS_NMEL {NMEL}\n",
         f"#define KWS_NB {QUADRO // 2 + 1}\n"]
    # banco mel compacto: para cada filtro, bin inicial, n e pesos
    ini, cnt, pes = [], [], []
    for r in MEL:
        nz = np.nonzero(r)[0]
        a = int(nz[0]) if len(nz) else 0; b = int(nz[-1]) + 1 if len(nz) else 0
        ini.append(a); cnt.append(b - a); pes.extend(r[a:b])
    h.append(f"static const uint16_t KWS_MEL_INI[{NMEL}] = {{ {', '.join(map(str, ini))} }};\n")
    h.append(f"static const uint16_t KWS_MEL_N[{NMEL}] = {{ {', '.join(map(str, cnt))} }};\n")
    h.append(arr_c("KWS_MEL_P", pes))
    h.append(arr_c("KWS_MU", mu)); h.append(arr_c("KWS_SD", sd))
    for i, c in enumerate(convs):
        w, b = c.get_weights()                      # (3,3,cin,cout)
        h.append(f"#define KWS_C{i}_CIN {w.shape[2]}\n#define KWS_C{i}_COUT {w.shape[3]}\n")
        h.append(arr_c(f"KWS_C{i}_W", w)); h.append(arr_c(f"KWS_C{i}_B", b))
    w, b = dense.get_weights()
    h.append(arr_c("KWS_D_W", w)); h.append(arr_c("KWS_D_B", b))
    os.makedirs(os.path.dirname(saida) or ".", exist_ok=True)
    open(saida, "w").write("".join(h))


def main():
    pasta, saida = os.path.expanduser(sys.argv[1]), sys.argv[2]
    F, Y, npos = monta(pasta)
    idx = np.random.permutation(len(F)); F, Y = F[idx], Y[idx]
    mu = F.reshape(-1, NMEL).mean(0); sd = F.reshape(-1, NMEL).std(0) + 1e-3
    Fn = ((F - mu) / sd)[..., None]
    nv = len(Fn) // 6
    m = rede()
    m.fit(Fn[nv:], Y[nv:], validation_data=(Fn[:nv], Y[:nv]), epochs=120, batch_size=64, verbose=2,
          class_weight={0: 1.0, 1: float(max(1.0, (Y == 0).sum() / max(1, (Y == 1).sum())))})
    p = m.predict(Fn[:nv], verbose=0)[:, 1]
    for lim in (0.5, 0.8, 0.9):
        fp = int(((p >= lim) & (Y[:nv] == 0)).sum()); fn = int(((p < lim) & (Y[:nv] == 1)).sum())
        print(f"validação lim={lim}: falsos positivos={fp}/{int((Y[:nv]==0).sum())}  falsos negativos={fn}/{int((Y[:nv]==1).sum())}")
    # vetor de teste p/ conferir o C: característica + saída de 1 exemplo positivo
    k = int(np.where(Y[:nv] == 1)[0][0])
    np.save(os.path.join(os.path.dirname(saida) or ".", "kws_teste.npy"), {"F": F[k], "p": float(p[k])}, allow_pickle=True)
    if os.environ.get("KWS_SALVA"):                     # p/ teste de equivalência C x Python
        m.save(os.environ["KWS_SALVA"]); np.save(os.environ["KWS_SALVA"] + ".norm.npy", np.stack([mu, sd]))
    exporta(m, mu, sd, saida, f"amostras: {npos} positivas originais, {len(F)} janelas após aumento")
    print("exportado:", saida, f"({m.count_params()} parâmetros)")


if __name__ == "__main__":
    main()
