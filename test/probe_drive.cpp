// probe_drive — saturacion DRIVE propia (F2.3): asimetrica con dominance de
// IMPARES (mas 3er/5o que el Neve, que es predominantemente par), mas peso de
// Graves (estante +6·drive dB a 150 Hz antes del clipper), ganancia de pequena
// senal = 1, y OS x4 sin alias audible.
#include "dsp.h"
#include <cstdio>
#include <cmath>
#include <vector>

static int fails = 0;
static void CHECK(bool ok, const char *msg, double got, double want, double tol) {
  printf("  %s : %-52s got=%8.2f want=%8.2f (tol %.2f)\n", ok ? "ok  " : "FALLO",
         msg, got, want, tol);
  if (!ok) fails = 1;
}

// Goertzel: magnitud en un bin k entero de N (coherente con sr)
static double goertzel(const double *x, int N, int k) {
  double w = 2.0 * M_PI * k / N, c = 2 * cos(w), s1 = 0, s2 = 0;
  for (int i = 0; i < N; ++i) { double s = x[i] + c * s1 - s2; s2 = s1; s1 = s; }
  double re = s1 - s2 * cos(w), im = s2 * sin(w);
  return 2.0 * sqrt(re * re + im * im) / N;
}

static double pv[P_NPARAMS];
static void base(double drive, bool on) {
  for (int i = 0; i < P_NPARAMS; ++i) pv[i] = PARAM_DEFS[i].def;
  // DRIVE sin boton: el pote en 0 = OFF (ley nueva, sesion 3)
  pv[P_DRIVE] = on ? drive : 0.0;
}

// corre DRIVE con senal coherente f = k0*sr/N sobre un stream CONTINUO (fase
// que avanza siempre: reciclar el mismo bloque reiniciaria la fase y crearia
// un discontinuo -> DC falso), devuelve el ultimo bloque de salida
static std::vector<double> run(XxlDSP &dsp, double amp, int k0) {
  const double sr = 44100; const int N = 16384;
  double f = k0 * sr / N;
  static double in[N], oL[N], oR[N];
  double *ins[2] = {in, in};
  double *outs[2] = {oL, oR};
  double phase = 0;
  int blocks = 24;                          // ~8.9 s: DC-blocker asentado
  for (int b = 0; b < blocks; ++b) {
    for (int i = 0; i < N; ++i) in[i] = amp * sin(2 * M_PI * f * (phase++) / sr);
    dsp.process(ins, outs, N);
  }
  // ultimo bloque: la fase al inicio es multiple entero de periodos (k0*N/sr
  // = k0/2.69... no) -> para medir coherente, RE-ALINEAMOS: el ultimo bloque
  // se rellena empezando en fase 0 y se procesa con el estado ya asentado
  for (int i = 0; i < N; ++i) in[i] = amp * sin(2 * M_PI * f * i / sr);
  dsp.process(ins, outs, N);
  return std::vector<double>(oR, oR + N);
}

int main() {
  const double sr = 44100; const int N = 16384;
  printf("== probe_drive :: harmonicos, asimetria, peso LF, alias ==\n");

  // A) drive=0 con boton ON: bypass exacto
  {
    XxlDSP dsp; dsp.setSampleRate(sr); dsp.reset();
    base(0.0, true); dsp.refresh(pv);
    auto out = run(dsp, 0.3, 37);
    double h1 = goertzel(out.data(), N, 37);
    double thd = 0;
    for (int h = 2; h <= 10; ++h) thd += goertzel(out.data(), N, 37 * h);
    CHECK(thd / h1 < 0.002, "drive 0: esencialmente lineal (THD<0.2%)",
          20 * log10(thd / h1), -54, 6);
  }

  // B) drive=1 a ~100 Hz: impares dominantes sobre el par, 3er y 5o presentes
  {
    XxlDSP dsp; dsp.setSampleRate(sr); dsp.reset();
    base(1.0, true); dsp.refresh(pv);
    auto out = run(dsp, 0.30, 37);          // 99.6 Hz coherente
    double h1 = goertzel(out.data(), N, 37);
    double h2 = goertzel(out.data(), N, 74);
    double h3 = goertzel(out.data(), N, 111);
    double h5 = goertzel(out.data(), N, 185);
    double h3db = 20 * log10(h3 / h1), h2db = 20 * log10(h2 / h1);
    double h5db = 20 * log10(h5 / h1);
    printf("       H2=%.1f  H3=%.1f  H5=%.1f dB (rel. H1)\n", h2db, h3db, h5db);
    CHECK(h3db > -20.0, "drive 1: 3er arm. fuerte (>= -20 dB)", h3db, -12, 8);
    CHECK(h3db > h2db + 6.0, "impares domina sobre el par (H3 > H2+6 dB)",
          h3db - h2db, 10, 8);
    CHECK(h5db > -40.0, "5o arm. presente (>= -40 dB)", h5db, -25, 15);
    CHECK(h2db > -60.0 && h2db < -18.0, "par presente pero moderado (-60..-18 dB)",
          h2db, -30, 30);
  }

  // C) peso en Graves: al mismo nivel, saturar 100 Hz > saturar 5 kHz
  {
    XxlDSP a; a.setSampleRate(sr); a.reset(); base(1.0, true); a.refresh(pv);
    auto oLo = run(a, 0.30, 37);
    XxlDSP b; b.setSampleRate(sr); b.reset(); base(1.0, true); b.refresh(pv);
    auto oHi = run(b, 0.30, 1858);          // ~5000.6 Hz
    double thdLo = 0, h1Lo = goertzel(oLo.data(), N, 37);
    for (int h = 2; h <= 8; ++h) thdLo += goertzel(oLo.data(), N, 37 * h);
    double thdHi = 0, h1Hi = goertzel(oHi.data(), N, 1858);
    for (int h = 2; h <= 4; ++h) thdHi += goertzel(oHi.data(), N, 1858 * h);
    double rLo = 20 * log10(thdLo / h1Lo), rHi = 20 * log10(thdHi / h1Hi);
    printf("       THD 100Hz=%.1f dB   THD 5k=%.1f dB\n", rLo, rHi);
    CHECK(rLo > rHi + 4.0, "LF satura mas que HF (THD_100 > THD_5k + 4 dB)",
          rLo - rHi, 8, 8);
  }

  // D) OS x4: sin alias audible a 5 kHz drive 1 (el 7o arm. 35 kHz aliasaria
  //    a 9.1 kHz; debe quedar <= -28 dB rel. H1)
  {
    XxlDSP dsp; dsp.setSampleRate(sr); dsp.reset();
    base(1.0, true); dsp.refresh(pv);
    auto out = run(dsp, 0.30, 1858);
    double h1 = goertzel(out.data(), N, 1858);
    // 7o arm = 7·f -> al bajar a la tasa base aliasa en sr-7f, que cae EXACTO
    // en el bin N-7·k0 = 3378 (coherente)
    double alias = goertzel(out.data(), N, N - 7 * 1858);
    double db = 20 * log10(alias / h1);
    printf("       bin 3378 (~9096 Hz, alias exacto del 7o arm. de 5k) = %.1f dB rel H1\n", db);
    CHECK(db < -28.0, "OS x4: alias 7o arm <= -28 dB", db, -45, 17);
  }

  // E) sin DC: media tras DC-blocker
  {
    XxlDSP dsp; dsp.setSampleRate(sr); dsp.reset();
    base(1.0, true); dsp.refresh(pv);
    auto out = run(dsp, 0.30, 37);
    // componente DC real = Goertzel en el bin 0 (el DC-blocker a 8 Hz deja un
    // tilt sub-100 Hz < -50 dB rel H1; la media de bloque no es indicador)
    double dc = goertzel(out.data(), N, 0);
    double h1 = goertzel(out.data(), N, 37);
    CHECK(dc < 0.002 * h1, "componente DC < 0.2% de H1", 20 * log10(dc / h1 + 1e-12),
          -74, 25);
  }

  // F) ganancia de pequena senal = 1: nivel -30 dBFS drive 1 -> |gain| ~ 1..+?
  {
    XxlDSP dsp; dsp.setSampleRate(sr); dsp.reset();
    base(1.0, true); dsp.refresh(pv);
    auto out = run(dsp, 0.0316, 37);        // -30 dBFS
    double h1 = goertzel(out.data(), N, 37);
    double inAmp = 0.0316;                  // Goertzel de A·sin = A
    double g = 20 * log10(h1 / inAmp);
    // el estante LF (+6·drive dB a 150 Hz) esta en transicion a 99.6 Hz:
    // ganancia esperada ~ +4.5..+6 dB
    CHECK(g > 3.0 && g < 7.0, "sonda pequena senal: ganancia = estante LF (~+5 dB)",
          g, 5.0, 2.0);
  }

  printf(fails ? "\nprobe_drive: HAY FALLOS\n" : "\nprobe_drive: TODO OK\n");
  return fails;
}
