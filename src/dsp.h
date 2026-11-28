#pragma once
// ---------------------------------------------------------------------------
// DSP del Apolo XXL 4k E. Fase 0: PASAMANO estéreo (float in-place).
// Las fases F2/F3 irán añadiendo: TRIM/DRIVE, filtros 18/12 dB/oct, EQ '242,
// dinámica RMS + make-up, ruteo, oversampling x4 (ver docs/ESPEC.md §4-§9).
// ---------------------------------------------------------------------------
#include <cmath>
#include <cstring>

struct XxlDSP {
  double sr = 44100.0;

  // Medidor (F3): GR máxima del bloque en dB, 0 = sin reducción.
  double grDb = 0.0;
  bool clipping = false;

  void setSampleRate(double s) { sr = s <= 0 ? 44100.0 : s; }
  void reset() { grDb = 0.0; clipping = false; }

  // F0: pasamano puro. in/out pueden ser los mismos punteros (in-place).
  void process(double *const *in, double *const *out, int n) {
    grDb = 0.0;
    if (out[0] == in[0] && out[1] == in[1]) return;   // in-place: ya pasado
    for (int c = 0; c < 2; ++c)
      for (int i = 0; i < n; ++i) out[c][i] = in[c][i];
  }
};
