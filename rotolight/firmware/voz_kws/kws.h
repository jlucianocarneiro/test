// =====================================================================
// kws.h — detector do comando de voz ("OK, ESP. Ligar Rotolight.")
//
// Espelha exatamente o treina_kws.py: janela de 2 s a 16 kHz, quadros de
// 512 (Hann) com passo 320, FFT -> potência -> 40 filtros mel -> log ->
// normalização -> 3 conv 3x3 stride 2 (ReLU, padding "same" do TF) ->
// média global -> densa(2) -> softmax. Pesos em modelo_kws.h (gerado).
// =====================================================================
#pragma once
#pragma GCC optimize ("O3")
#include <math.h>
#include <string.h>
#include "modelo_kws.h"

namespace kws {

// ---------------- FFT radix-2 complexa de 512 pontos ------------------
static float tw_re[KWS_QUADRO / 2], tw_im[KWS_QUADRO / 2], hann[KWS_QUADRO];
static uint16_t rev[KWS_QUADRO];

inline void prepara() {
  int bits = 0; while ((1 << bits) < KWS_QUADRO) bits++;
  for (int i = 0; i < KWS_QUADRO; i++) {
    int r = 0; for (int b = 0; b < bits; b++) if (i & (1 << b)) r |= 1 << (bits - 1 - b);
    rev[i] = r;
    hann[i] = 0.5f - 0.5f * cosf(2.0f * (float)M_PI * i / KWS_QUADRO);
  }
  for (int k = 0; k < KWS_QUADRO / 2; k++) {
    tw_re[k] = cosf(-2.0f * (float)M_PI * k / KWS_QUADRO);
    tw_im[k] = sinf(-2.0f * (float)M_PI * k / KWS_QUADRO);
  }
}

inline void fft(float* re, float* im) {
  for (int i = 0; i < KWS_QUADRO; i++) if (i < rev[i]) {
    float t = re[i]; re[i] = re[rev[i]]; re[rev[i]] = t;
    t = im[i]; im[i] = im[rev[i]]; im[rev[i]] = t;
  }
  for (int len = 2; len <= KWS_QUADRO; len <<= 1) {
    int meio = len >> 1, passo = KWS_QUADRO / len;
    for (int i = 0; i < KWS_QUADRO; i += len)
      for (int j = 0; j < meio; j++) {
        float wr = tw_re[j * passo], wi = tw_im[j * passo];
        int a = i + j, b = a + meio;
        float xr = re[b] * wr - im[b] * wi, xi = re[b] * wi + im[b] * wr;
        re[b] = re[a] - xr; im[b] = im[a] - xi;
        re[a] += xr;        im[a] += xi;
      }
  }
}

// ---------------- um quadro: 512 amostras -> 40 log-mel normalizados -----
inline void quadro(const int16_t* x, float* saida) {
  static float re[KWS_QUADRO], im[KWS_QUADRO], pot[KWS_NB];
  for (int i = 0; i < KWS_QUADRO; i++) { re[i] = (x[i] / 32768.0f) * hann[i]; im[i] = 0; }
  fft(re, im);
  for (int k = 0; k < KWS_NB; k++) pot[k] = re[k] * re[k] + im[k] * im[k];
  int p = 0;
  for (int m = 0; m < KWS_NMEL; m++) {
    float s = 0;
    for (int k = 0; k < KWS_MEL_N[m]; k++) s += pot[KWS_MEL_INI[m] + k] * KWS_MEL_P[p + k];
    p += KWS_MEL_N[m];
    saida[m] = (logf(s + 1e-6f) - KWS_MU[m]) / KWS_SD[m];
  }
}

// ---------------- características log-mel normalizadas ----------------
// audio: KWS_JAN amostras int16 em ordem cronológica. saida: [NQ][NMEL].
inline void caracteristicas(const int16_t* audio, float* saida) {
  static float re[KWS_QUADRO], im[KWS_QUADRO], pot[KWS_NB];
  for (int q = 0; q < KWS_NQ; q++) {
    const int16_t* x = audio + q * KWS_PASSO;
    for (int i = 0; i < KWS_QUADRO; i++) { re[i] = (x[i] / 32768.0f) * hann[i]; im[i] = 0; }
    fft(re, im);
    for (int k = 0; k < KWS_NB; k++) pot[k] = re[k] * re[k] + im[k] * im[k];
    int p = 0;
    for (int m = 0; m < KWS_NMEL; m++) {
      float s = 0;
      for (int k = 0; k < KWS_MEL_N[m]; k++) s += pot[KWS_MEL_INI[m] + k] * KWS_MEL_P[p + k];
      p += KWS_MEL_N[m];
      saida[q * KWS_NMEL + m] = (logf(s + 1e-6f) - KWS_MU[m]) / KWS_SD[m];
    }
  }
}

// ---------------- convolução 3x3 stride 2, padding "same" (regra do TF) --
inline void conv(const float* in, int H, int W, int CI,
                 const float* w, const float* b, int CO, float* out, int& HO, int& WO) {
  HO = (H + 1) / 2; WO = (W + 1) / 2;
  int padT = max(0, (HO - 1) * 2 + 3 - H) / 2, padL = max(0, (WO - 1) * 2 + 3 - W) / 2;
  for (int y = 0; y < HO; y++)
    for (int x = 0; x < WO; x++) {
      float* o = out + (y * WO + x) * CO;
      for (int co = 0; co < CO; co++) o[co] = b[co];
      for (int ky = 0; ky < 3; ky++) {
        int iy = y * 2 + ky - padT; if (iy < 0 || iy >= H) continue;
        for (int kx = 0; kx < 3; kx++) {
          int ix = x * 2 + kx - padL; if (ix < 0 || ix >= W) continue;
          const float* v = in + (iy * W + ix) * CI;
          const float* wk = w + (ky * 3 + kx) * CI * CO;
          for (int ci = 0; ci < CI; ci++) {
            float a = v[ci]; const float* wr = wk + ci * CO;
            for (int co = 0; co < CO; co++) o[co] += a * wr[co];
          }
        }
      }
      for (int co = 0; co < CO; co++) if (o[co] < 0) o[co] = 0;   // ReLU
    }
}

// Rede sobre as características já prontas f[NQ][NMEL] (ordem cronológica).
// Copia um vetor de pesos da flash para a RAM interna (acesso muito mais rápido).
inline const float* naRam(const float* src, size_t n) {
  float* d = (float*)heap_caps_malloc(n * sizeof(float), MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
  if (!d) return src;
  memcpy(d, src, n * sizeof(float));
  return d;
}

inline float rede(const float* f) {
  static float *a0 = nullptr, *a1 = nullptr, *a2 = nullptr;
  static const float *pw0, *pw1, *pw2;
  if (!a0) {
    a0 = (float*)heap_caps_malloc(sizeof(float) * ((KWS_NQ + 1) / 2) * ((KWS_NMEL + 1) / 2) * KWS_C0_COUT, MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
    a1 = (float*)heap_caps_malloc(sizeof(float) * ((KWS_NQ + 3) / 4) * ((KWS_NMEL + 3) / 4) * KWS_C1_COUT, MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
    a2 = (float*)heap_caps_malloc(sizeof(float) * ((KWS_NQ + 7) / 8) * ((KWS_NMEL + 7) / 8) * KWS_C2_COUT, MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
    if (!a0 || !a1 || !a2) {
      Serial.printf("KWS: FALTOU RAM p/ ativacoes (a0=%p a1=%p a2=%p, livre interna=%u)\n", a0, a1, a2,
                    (unsigned)heap_caps_get_free_size(MALLOC_CAP_INTERNAL));
      return 0;
    }
    pw0 = naRam(KWS_C0_W, sizeof(KWS_C0_W) / sizeof(float));
    pw1 = naRam(KWS_C1_W, sizeof(KWS_C1_W) / sizeof(float));
    pw2 = naRam(KWS_C2_W, sizeof(KWS_C2_W) / sizeof(float));
    Serial.printf("KWS: pesos na %s/%s/%s, RAM interna livre=%u\n",
                  pw0 == KWS_C0_W ? "flash" : "RAM", pw1 == KWS_C1_W ? "flash" : "RAM", pw2 == KWS_C2_W ? "flash" : "RAM",
                  (unsigned)heap_caps_get_free_size(MALLOC_CAP_INTERNAL));
  }
  int h, w, h1, w1, h2, w2;
  conv(f,  KWS_NQ, KWS_NMEL, 1,           pw0, KWS_C0_B, KWS_C0_COUT, a0, h,  w);
  conv(a0, h,  w,  KWS_C0_COUT,           pw1, KWS_C1_B, KWS_C1_COUT, a1, h1, w1);
  conv(a1, h1, w1, KWS_C1_COUT,           pw2, KWS_C2_B, KWS_C2_COUT, a2, h2, w2);
  float g[KWS_C2_COUT] = {0};
  for (int i = 0; i < h2 * w2; i++) for (int c = 0; c < KWS_C2_COUT; c++) g[c] += a2[i * KWS_C2_COUT + c];
  for (int c = 0; c < KWS_C2_COUT; c++) g[c] /= (h2 * w2);
  float z0 = KWS_D_B[0], z1 = KWS_D_B[1];
  for (int c = 0; c < KWS_C2_COUT; c++) { z0 += g[c] * KWS_D_W[c * 2]; z1 += g[c] * KWS_D_W[c * 2 + 1]; }
  float mx = z0 > z1 ? z0 : z1, e0 = expf(z0 - mx), e1 = expf(z1 - mx);
  return e1 / (e0 + e1);
}

// Probabilidade a partir de 2 s de áudio (usado no teste no PC).
inline float prob(const int16_t* audio) {
  static float* f = nullptr;
  if (!f) f = (float*)malloc(sizeof(float) * KWS_NQ * KWS_NMEL);
  caracteristicas(audio, f);
  return rede(f);
}

}  // namespace kws
