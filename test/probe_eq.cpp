// probe_eq — EQ '242 Rev.4 del XXL 4k E (ESPEC §10 + CIRCUITO §11.1).
// Targets del memorando SSL (15-Nov-1985): techos shelf ±15 / bell ±18;
// Q bell HF 1.0 / LF 1.7; medios Q 0.5–4.5; picos de bell exactos en f0.
#include "dsp.h"
#include <cstdio>
#include <cmath>
#include <initializer_list>

static int fails = 0;
static void CHECK(bool ok, const char *msg, double got, double want, double tol) {
  printf("  %s : %-52s got=%8.2f want=%8.2f (tol %.2f)\n", ok ? "ok  " : "FALLO",
         msg, got, want, tol);
  if (!ok) fails = 1;
}

struct Eq {
  EqBand lf, lmf, hmf, hf;
  double sr = 44100;
  void upd() { lf.update(sr); lmf.update(sr); hmf.update(sr); hf.update(sr); }
  double mag(double f) {
    double a, b, c, d;
    lf.bq.response(f, sr, &a, nullptr); lmf.bq.response(f, sr, &b, nullptr);
    hmf.bq.response(f, sr, &c, nullptr); hf.bq.response(f, sr, &d, nullptr);
    return a + b + c + d;
  }
};

int main() {
  printf("== probe_eq :: EQ '242 Rev.4 (LF/LMF/HMF/HF) ==\n");

  // plano con gain 0
  {
    Eq e; e.upd();
    double worst = 0;
    for (double f : {30.0, 100.0, 440.0, 1000.0, 3000.0, 10000.0, 20000.0})
      worst = std::max(worst, std::fabs(e.mag(f)));
    CHECK(worst < 0.05, "gain 0 = plano (+-0.05 dB) en 30 Hz..20 kHz", worst, 0.0, 0.05);
  }

  // ---- LF bell +18 @ 80 Hz, Q 1.7 ---------------------------------------------
  {
    Eq e;
    e.lf.gain = 18; e.lf.freq = 80; e.lf.bell = true; e.lf.q = 1.7;
    e.upd();
    CHECK(std::fabs(e.mag(80) - 18.0) < 0.3, "LF bell +18 pico exacto en 80 Hz", e.mag(80), 18, 0.3);
    // simetría log: f_low*f_high = f0² en los puntos iguales
    double f1 = 40, f2 = 160;   // producto = 80²
    CHECK(std::fabs(e.mag(f1) - e.mag(f2)) < 0.5, "LF bell simetría log (40 vs 160 Hz)",
          e.mag(f1) - e.mag(f2), 0, 0.5);
    // espejo boost/cut
    Eq ec; ec.lf.gain = -18; ec.lf.freq = 80; ec.lf.bell = true; ec.lf.q = 1.7; ec.upd();
    CHECK(std::fabs(e.mag(120) + ec.mag(120)) < 0.3, "LF bell espejo ±18 en 120 Hz",
          e.mag(120) + ec.mag(120), 0, 0.3);
  }

  // ---- LF shelf: techo ±15 (Rev.4) y meseta ------------------------------------
  {
    Eq e;
    e.lf.gain = 18; e.lf.freq = 40; e.lf.bell = false; e.lf.lowShelf = true;  // pide 18 -> limita 15
    e.upd();
    double mLow = e.mag(4);                                  // 10x fc abajo
    CHECK(std::fabs(mLow - 15.0) < 1.2, "LF shelf pide +18 -> techo +15 (meseta en 4 Hz)",
          mLow, 15.0, 1.2);
    double mHigh = e.mag(4000);                              // muy lejos: 0
    CHECK(std::fabs(mHigh) < 0.3, "LF shelf 0 dB arriba (4 kHz)", mHigh, 0, 0.3);
    CHECK(std::fabs(e.mag(40) - 7.5) < 2.0, "LF shelf -6dB~ en fc (meseta/2)", e.mag(40), 7.5, 2.0);
  }

  // ---- HF bell +18 @ 12 kHz, Q 1.0 ----------------------------------------------
  {
    Eq e;
    e.hf.gain = 18; e.hf.freq = 12000; e.hf.bell = true; e.hf.q = 1.0;
    e.upd();
    CHECK(std::fabs(e.mag(12000) - 18.0) < 0.3, "HF bell +18 pico en 12 kHz", e.mag(12000), 18, 0.3);
  }

  // ---- HF shelf +15: meseta arriba ------------------------------------------------
  {
    Eq e;
    e.hf.gain = 15; e.hf.freq = 1500; e.hf.bell = false;
    e.upd();
    double mHi = e.mag(15000);   // 10x fc
    CHECK(std::fabs(mHi - 15.0) < 1.2, "HF shelf +15 meseta en 10x fc", mHi, 15.0, 1.2);
    CHECK(std::fabs(e.mag(150)) < 0.3, "HF shelf 0 dB abajo (150 Hz)", e.mag(150), 0, 0.3);
  }

  // ---- HMF/LMF paramétricas: pico y ancho con Q ----------------------------------
  {
    Eq e;
    e.hmf.gain = 12; e.hmf.freq = 3000; e.hmf.q = 1.4; e.hmf.bell = true;
    e.upd();
    CHECK(std::fabs(e.mag(3000) - 12.0) < 0.3, "HMF +12 @3k Q1.4 pico", e.mag(3000), 12, 0.3);
    Eq e2 = e;
    e2.hmf.q = 4.5; e2.upd();
    CHECK(std::fabs(e2.mag(3000) - 12.0) < 0.3, "HMF Q4.5 pico sigue en 12 dB", e2.mag(3000), 12, 0.3);
    // el ancho de banda estrecha con Q: en f0(1+1/2Q)=3333 Hz, Q4.5 cae muy
    // por debajo del pico y mas de lo que cae Q1.4 (la banda se estrecha)
    double f3 = 3000 * (1.0 + 1.0 / (2 * 4.5));
    double m3 = e2.mag(f3);
    CHECK(m3 < 6.5 && (12.0 - m3) > (12.0 - e.mag(f3)) + 2.0,
          "HMF Q4.5: banda mas estrecha que Q1.4 en 3333 Hz", m3, 6.0, 1.5);
    Eq e3 = e;
    e3.hmf.q = 0.5; e3.upd();
    CHECK(std::fabs(e3.mag(3000) - 12.0) < 0.4, "HMF Q0.5 pico 12 dB (ancho)", e3.mag(3000), 12, 0.4);
    // LMF 160 Hz y 2.2 kHz extremos de rango
    Eq e4;
    e4.lmf.gain = 15; e4.lmf.freq = 160; e4.lmf.q = 2.0; e4.lmf.bell = true; e4.upd();
    CHECK(std::fabs(e4.mag(160) - 15.0) < 0.3, "LMF pico en extremo 160 Hz", e4.mag(160), 15, 0.3);
    e4.lmf.freq = 2200; e4.upd();
    CHECK(std::fabs(e4.mag(2200) - 15.0) < 0.3, "LMF pico en extremo 2.2 kHz", e4.mag(2200), 15, 0.3);
  }

  // ---- suma de bandas sin explotar la suma lineal (interacción suave) -------------
  {
    Eq e;
    e.lf.gain = 15; e.lf.bell = false; e.lf.lowShelf = true; e.lf.freq = 40;
    e.hf.gain = 15; e.hf.bell = false; e.hf.lowShelf = false; e.hf.freq = 15000;
    e.upd();
    double mid = e.mag(1000);
    CHECK(std::fabs(mid) < 1.0, "LF+15 shelf y HF+15 shelf: centro 1 k ~ 0 dB", mid, 0, 1.0);
  }

  printf(fails ? "\nprobe_eq: HAY FALLOS\n" : "\nprobe_eq: TODO OK\n");
  return fails;
}
