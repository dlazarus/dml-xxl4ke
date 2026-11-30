// probe_eq — EQ '242 Rev.4 del XXL 4k E (ESPEC §10 + CIRCUITO §11.1).
// Targets del memorando SSL (15-Nov-1985): techos shelf ±15 / bell ±18;
// Q bell HF 1.0 / LF 1.7; medios Q 0.5–4.0 (param; serigrafía 3, F6.4); picos bell en f0.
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
    // (sesion 5) con el estante de 1er orden la ESQUINA -3 dB esta en el dial: en fc
    // queda meseta-3, no meseta/2 (que era el modelo RBJ de 2º orden S=1).
    CHECK(std::fabs(e.mag(40) - (mLow - 3.0)) < 0.6, "LF shelf: fc = esquina -3 dB de la meseta",
          e.mag(40), mLow - 3.0, 0.6);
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
    // S=0.35 (estante suave medido) => la transicion es mas ancha: a 10x fc abajo
    // (150 Hz con fc 1500) queda un resto de ~0.4 dB.  ANTES (S=1) se pedia 0.0+-0.3.
    // El estante de 1er orden deja ~1.1 dB de resto a 0.1x fc (transicion de un solo
    // polo, como la mesa): con el RBJ de 2o orden (S=1) era 0.0.
    CHECK(e.mag(150) < 1.6 && e.mag(150) > -0.3, "HF shelf +15: resto < 1.6 dB en 0.1x fc",
          e.mag(150), 1.1, 0.5);
  }

  // ---- HMF/LMF paramétricas: pico y ancho con Q ----------------------------------
  {
    Eq e;
    e.hmf.gain = 12; e.hmf.freq = 3000; e.hmf.q = 1.4; e.hmf.bell = true;
    e.upd();
    CHECK(std::fabs(e.mag(3000) - 12.0) < 0.3, "HMF +12 @3k Q1.4 pico", e.mag(3000), 12, 0.3);
    Eq e2 = e;
    e2.hmf.q = 3.0; e2.upd();     // Q serigrafiada 3; techo real 4 (F6.4); techo 17.1 dB
    CHECK(std::fabs(e2.mag(3000) - 12.0) < 0.3, "HMF Q3.0 pico sigue en 12 dB", e2.mag(3000), 12, 0.3);
    // el ancho de banda estrecha con Q: en f0(1+1/2Q)=3500 Hz, Q3.0 cae muy
    // por debajo del pico y mas de lo que cae Q1.4 (la banda se estrecha)
    double f3 = 3000 * (1.0 + 1.0 / (2 * 3.0));
    double m3 = e2.mag(f3);
    // (sesion 5, ley pole-Q) la banda es mas ANCHA que con la ley vieja: sigue
    // estrechandose con Q, pero menos.  Medido: Q1.4 -> 9.4 dB, Q3.0 -> 6.9 dB en 3500 Hz.
    CHECK(m3 < 10.0 && (12.0 - m3) > (12.0 - e.mag(f3)) + 1.0,
          "HMF Q3.0: banda mas estrecha que Q1.4 en 3500 Hz (ley pole-Q)", m3, 7.0, 3.0);
    Eq e3 = e;
    e3.hmf.q = 0.5; e3.upd();
    CHECK(std::fabs(e3.mag(3000) - 12.0) < 0.4, "HMF Q0.5 pico 12 dB (ancho)", e3.mag(3000), 12, 0.4);
    // Extremos del rango del FRONTAL de consola (CIRCUITO §3, S2/S5):
    // LF 30-450 · LMF 200-2500 · HMF 600-7000 · HF 1500-16000 Hz
    Eq e4;
    e4.lmf.gain = 15; e4.lmf.freq = 200; e4.lmf.q = 2.0; e4.lmf.bell = true; e4.upd();
    CHECK(std::fabs(e4.mag(200) - 15.0) < 0.3, "LMF pico en extremo 200 Hz", e4.mag(200), 15, 0.3);
    e4.lmf.freq = 2500; e4.upd();
    CHECK(std::fabs(e4.mag(2500) - 15.0) < 0.3, "LMF pico en extremo 2.5 kHz", e4.mag(2500), 15, 0.3);
    Eq e5;
    e5.hmf.gain = 15; e5.hmf.freq = 600; e5.hmf.q = 2.0; e5.hmf.bell = true; e5.upd();
    CHECK(std::fabs(e5.mag(600) - 15.0) < 0.3, "HMF pico en extremo 600 Hz", e5.mag(600), 15, 0.3);
    e5.hmf.freq = 7000; e5.upd();
    CHECK(std::fabs(e5.mag(7000) - 15.0) < 0.3, "HMF pico en extremo 7 kHz", e5.mag(7000), 15, 0.3);
    Eq e6;
    e6.lf.gain = 18; e6.lf.freq = 30; e6.lf.q = 1.7; e6.lf.bell = true; e6.upd();
    CHECK(std::fabs(e6.mag(30) - 18.0) < 0.4, "LF bell pico en extremo 30 Hz", e6.mag(30), 18, 0.4);
    e6.lf.freq = 450; e6.upd();
    CHECK(std::fabs(e6.mag(450) - 18.0) < 0.4, "LF bell pico en extremo 450 Hz", e6.mag(450), 18, 0.4);
    Eq e7;
    e7.hf.gain = 18; e7.hf.freq = 16000; e7.hf.q = 1.0; e7.hf.bell = true; e7.upd();
    CHECK(std::fabs(e7.mag(16000) - 18.0) < 0.5, "HF bell pico en extremo 16 kHz", e7.mag(16000), 18, 0.5);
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

  // ---- SESION 5: techo de campana SEGUN la Q (memorando Rev.4, CIRCUITO §11.1)
  //  Cita literal: HMF/IMF "±15 dB (lowest Q) / ±18 dB (highest Q)".
  //  Solo en bandas con Q variable (LMF/HMF); LF/HF bell (Q fija) siguen a ±18.
  {
    auto band = [](double q, double gain) {
      Eq e; e.hmf.gain = gain; e.hmf.freq = 1000; e.hmf.q = q; e.hmf.bell = true;
      e.hmf.qVar = true; e.upd(); return e;
    };
    double c1 = band(0.5, 18).mag(1000), c2 = band(1.75, 18).mag(1000), c3 = band(3.0, 18).mag(1000);
    double c4 = band(4.0, 18).mag(1000);
    CHECK(std::fabs(c1 - 15.0) < 0.3, "HMF Q0.5 (banda ancha): techo +15 dB (Rev.4)", c1, 15.0, 0.3);
    // (1.75 ya NO es las 12 h: con TAP_QMAP las 12 h son Q 1.5 -- probe_dials)
    // F6.4 (sesion 13): el techo 15->18 se interpola en el Q REAL de la mesa 0.5..4
    // (S2 Revival "0.5 to 4"; el memo dice 18 dB en la Q MAXIMA = 4, no en la pintada 3).
    CHECK(std::fabs(c2 - 16.07) < 0.3, "HMF Q1.75: techo +16.1 dB (interpolado 0.5..4)", c2, 16.07, 0.3);
    CHECK(std::fabs(c3 - 17.14) < 0.3, "HMF Q3.0: techo +17.1 dB (interpolado; tope pintado, no real)", c3, 17.14, 0.3);
    CHECK(std::fabs(c4 - 18.0) < 0.3, "HMF Q4.0 (tope REAL de la mesa, F6.4): techo +18 dB", c4, 18.0, 0.3);
    // monotono y acotado en todo el recorrido
    double worstMono = 0, prev = 0; bool first = true;
    for (double q = 0.5; q <= 4.0001; q += 0.05) {
      double c = band(q, 18).mag(1000);
      if (c < 14.99 || c > 18.01) worstMono = 100;
      if (!first && c < prev - 1e-9) worstMono = std::max(worstMono, prev - c);
      prev = c; first = false;
    }
    CHECK(worstMono < 1e-6, "techo monotono creciente con Q en 0.5..4.0", worstMono, 0, 1e-6);
    // el recorte es SIMETRICO: -18 pedido cae al mismo techo negativo
    double dn = band(0.5, -18).mag(1000);
    CHECK(std::fabs(dn + 15.0) < 0.3, "HMF Q0.5 corte: techo -15 dB (espejo)", dn, -15.0, 0.3);
    // por debajo del techo la ley NO altera nada (12 dB sigue siendo 12)
    CHECK(std::fabs(band(0.5, 12).mag(1000) - 12.0) < 0.3, "HMF Q0.5 +12 dB: sin recortar", band(0.5, 12).mag(1000), 12, 0.3);
    // LF/HF bell (Q fija) NO llevan la ley
    Eq e;
    e.lf.gain = 18; e.lf.freq = 80; e.lf.q = 1.7; e.lf.bell = true; e.lf.qVar = false; e.upd();
    CHECK(std::fabs(e.mag(80) - 18.0) < 0.3, "LF bell (Q fija) sigue a +18 dB", e.mag(80), 18, 0.3);
    Eq e2;
    e2.hf.gain = 18; e2.hf.freq = 8000; e2.hf.q = 1.0; e2.hf.bell = true; e2.hf.qVar = false; e2.upd();
    CHECK(std::fabs(e2.mag(8000) - 18.0) < 0.3, "HF bell (Q fija) sigue a +18 dB", e2.mag(8000), 18, 0.3);
    // Y por el DSP completo (refresh): las medianas llevan la ley puesta
    XxlDSP d; double v[P_NPARAMS];
    for (int i = 0; i < P_NPARAMS; ++i) v[i] = PARAM_DEFS[i].def;
    v[P_EQ_IN] = 1; v[P_HMF_GAIN] = 18; v[P_HMF_FREQ] = 1000; v[P_HMF_Q] = 0.5;
    d.setSampleRate(44100); d.refresh(v);
    double m, ph;
    d.ch[0].hmf.bq.response(1000, 44100, &m, &ph);
    CHECK(std::fabs(m - 15.0) < 0.3, "DSP: HMF Q0.5 +18 pedido -> 15 dB real", m, 15.0, 0.3);
    v[P_HMF_Q] = 3.0; d.refresh(v);
    d.ch[0].hmf.bq.response(1000, 44100, &m, &ph);
    CHECK(std::fabs(m - 17.14) < 0.3, "DSP: HMF Q3.0 +18 pedido -> 17.1 dB real (F6.4)", m, 17.14, 0.3);
    v[P_HMF_Q] = 4.0; d.refresh(v);        // tope REAL de la mesa = fondo del pote (7 h)
    d.ch[0].hmf.bq.response(1000, 44100, &m, &ph);
    CHECK(std::fabs(m - 18.0) < 0.3, "DSP: HMF Q4.0 +18 pedido -> 18 dB real", m, 18.0, 0.3);
  }

  // ---- SESION 5: contra las CURVAS TRAZADAS del '242 (proxy publico) -------------
  // Fuente: midi-audio-expert.com / Bertom EQ Curve Analyzer sobre brainworx
  // bx_console SSL 4000 E, modulo 82E242 (dial 15 dB).  Los numeros de abajo salen de
  // trazar la curva pixel a pixel y normalizarla a SU PROPIO pico/meseta (test/ref/
  // bx242_fit.py): asi se compara la FORMA (ancho de banda), no la ley del dial de bx,
  // que pasa el pote ~1.5-4 dB por encima.  Nosotros respetamos el techo del memo
  // Rev.4 (shelf +-15 / bell +-18) y el Q max REAL de la mesa (F6.4: param 4.0; 3 solo
  // en la serigrafia).
  auto bwDb = [](Eq &e, double f0, double ref) {
    double pk = fabs(e.mag(f0)), lo = f0, hi = f0;
    double sgn = e.mag(f0) > 0 ? 1 : -1;
    double lvl = pk - ref;
    for (double f = f0; f >= 20; f *= 0.985) if (sgn * e.mag(f) < lvl) { lo = f; break; }
    for (double f = f0; f <= 20000; f *= 1.015) if (sgn * e.mag(f) < lvl) { hi = f; break; }
    return log2(hi / lo);
  };
  {
    // ---- HMF 1 kHz "wide Q" (serigrafia 0.5), +15 dB ---- ref: BW-3 2.43, BW-6 3.71
    Eq e; e.hmf.gain = 15; e.hmf.freq = 1000; e.hmf.q = 0.5; e.hmf.bell = true; e.hmf.qVar = true; e.upd();
    CHECK(fabs(bwDb(e, 1000, 3.0) - 2.43) < 0.5, "REF HMF Q0.5 +15: ancho -3 dB (ref 2.43 oct)", bwDb(e,1000,3.0), 2.43, 0.5);
    CHECK(fabs(bwDb(e, 1000, 6.0) - 3.71) < 0.8, "REF HMF Q0.5 +15: ancho -6 dB (ref 3.71 oct)", bwDb(e,1000,6.0), 3.71, 0.8);
    CHECK(fabs((e.mag(500) - e.mag(1000)) + 2.8) < 2.0, "REF HMF Q0.5 +15: delta 0.5x fc (-2.8)", e.mag(500)-e.mag(1000), -2.8, 2.0);
    CHECK(fabs((e.mag(5000) - e.mag(1000)) + 7.6) < 2.5, "REF HMF Q0.5 +15: delta 5x fc (-7.6)", e.mag(5000)-e.mag(1000), -7.6, 2.5);
    // con la LEY VIEJA (Q_rbj = Q_silk) el ancho era 1.24 oct -> 1.2 oct de error.
    // ---- HMF +6 dB misma Q ---- ref: BW-3 3.04
    Eq e6; e6.hmf.gain = 6; e6.hmf.freq = 1000; e6.hmf.q = 0.5; e6.hmf.bell = true; e6.hmf.qVar = true; e6.upd();
    CHECK(fabs(bwDb(e6, 1000, 3.0) - 3.04) < 0.6, "REF HMF Q0.5 +6: ancho -3 dB (ref 3.04 oct)", bwDb(e6,1000,3.0), 3.04, 0.6);
    // ---- HMF "sharp" (serigrafia 3.0), -15 dB ---- ref: BW-3 0.35, BW-6 0.60
    // OJO: su Q real equivale a ~4.5 (memo Rev.4); nuestro tope real es Q 4 (F6.4),
    // asi que admitimos banda algo mas ancha que la referencia.
    Eq es; es.hmf.gain = -15; es.hmf.freq = 1000; es.hmf.q = 3.0; es.hmf.bell = true; es.hmf.qVar = true; es.upd();
    double wS = bwDb(es, 1000, 3.0);
    CHECK(wS > 0.30 && wS < 1.00, "REF HMF sharp -15: ancho -3 dB en 0.30..1.00 (ref 0.35)", wS, 0.35, 0.65);
    CHECK(fabs(bwDb(es, 1000, 6.0) - 0.60) < 0.6, "REF HMF sharp -15: ancho -6 dB (~0.60 oct)", bwDb(es,1000,6.0), 0.60, 0.6);
    // F6.4: Q 4 (tope real, alcanzable al fondo del pote y por host) ESTRECHA mas que Q 3
    Eq e4s; e4s.hmf.gain = -15; e4s.hmf.freq = 1000; e4s.hmf.q = 4.0; e4s.hmf.bell = true;
    e4s.hmf.qVar = true; e4s.upd();
    double wS4 = bwDb(e4s, 1000, 3.0);
    printf("    HMF sharp: BW-3 Q3.0=%.3f oct -> Q4.0=%.3f oct\n", wS, wS4);
    CHECK(wS4 < wS - 0.02, "F6.4: Q4.0 banda mas estrecha que Q3.0", wS4, wS, 0.5);
    // ---- LMF 250 Hz Q ~1.1 ("medium"), -15 dB ---- ref: BW-3 1.27, BW-6 2.14
    Eq el; el.lmf.gain = -15; el.lmf.freq = 250; el.lmf.q = 1.1; el.lmf.bell = true; el.lmf.qVar = true; el.upd();
    CHECK(fabs(bwDb(el, 250, 3.0) - 1.27) < 0.5, "REF LMF Q1.1 -15: ancho -3 dB (ref 1.27 oct)", bwDb(el,250,3.0), 1.27, 0.5);
    CHECK(fabs(bwDb(el, 250, 6.0) - 2.14) < 0.7, "REF LMF Q1.1 -15: ancho -6 dB (ref 2.14 oct)", bwDb(el,250,6.0), 2.14, 0.7);
    // ---- LF bell 100 Hz (Q 1.7), +15 dB ---- ref: BW-3 0.74, BW-6 1.24
    Eq eb; eb.lf.gain = 15; eb.lf.freq = 100; eb.lf.q = 1.7; eb.lf.bell = true; eb.upd();
    CHECK(fabs(bwDb(eb, 100, 3.0) - 0.74) < 0.5, "REF LF bell +15: ancho -3 dB (ref 0.74 oct)", bwDb(eb,100,3.0), 0.74, 0.5);
    CHECK(fabs(bwDb(eb, 100, 6.0) - 1.24) < 0.6, "REF LF bell +15: ancho -6 dB (ref 1.24 oct)", bwDb(eb,100,6.0), 1.24, 0.6);
    // ---- HF bell 8 kHz (Q 1.0), +15 dB ---- ref: BW-3 1.56, BW-6 2.49
    // (la curva de bx lleva encima su corte HF global: el ancho por arriba sale mayor;
    //  se compara -3 dB y se admite +-0.6 oct)
    Eq eh; eh.hf.gain = 15; eh.hf.freq = 8000; eh.hf.q = 1.0; eh.hf.bell = true; eh.upd();
    CHECK(fabs(bwDb(eh, 8000, 3.0) - 1.56) < 0.7, "REF HF bell +15: ancho -3 dB (ref 1.56 oct)", bwDb(eh,8000,3.0), 1.56, 0.7);
    // ---- LF shelf 100 Hz +-15 dB: transicion SUAVE (S medida 0.26..0.40) ---------
    // Referencia normalizada a SU meseta (+16.6 / -17.3): deltas -3.4 / -7.6 / -13.0
    // en fc, 2x fc y 5x fc.  Nuestra meseta es el techo del memo (15 dB).
    Eq eL; eL.lf.gain = 15; eL.lf.freq = 100; eL.lf.bell = false; eL.lf.lowShelf = true; eL.upd();
    double pl = eL.mag(20);
    CHECK(fabs((eL.mag(100) - pl) + 3.4) < 2.5, "REF LF shelf +15: fc 3.4 dB bajo meseta", eL.mag(100)-pl, -3.4, 2.5);
    CHECK(fabs((eL.mag(200) - pl) + 7.6) < 2.5, "REF LF shelf +15: 2x fc 7.6 dB bajo meseta", eL.mag(200)-pl, -7.6, 2.5);
    CHECK(fabs((eL.mag(500) - pl) + 13.0) < 2.5, "REF LF shelf +15: 5x fc 13 dB bajo meseta", eL.mag(500)-pl, -13.0, 2.5);
    Eq eC; eC.lf.gain = -15; eC.lf.freq = 100; eC.lf.bell = false; eC.lf.lowShelf = true; eC.upd();
    double plC = eC.mag(20);
    CHECK(fabs((eC.mag(200) - plC) - 8.4) < 2.5, "REF LF shelf -15: 2x fc 8.4 dB sobre meseta", eC.mag(200)-plC, 8.4, 2.5);
    CHECK(fabs((eC.mag(500) - plC) - 13.9) < 2.5, "REF LF shelf -15: 5x fc 13.9 sobre meseta", eC.mag(500)-plC, 13.9, 2.5);
    // ---- HF shelf 10 kHz +15 dB: ref (meseta +13.6) deltas -8.0 @2k, -2.6 @5k -----
    Eq eH; eH.hf.gain = 15; eH.hf.freq = 10000; eH.hf.bell = false; eH.upd();
    double plH = eH.mag(19000);
    // OJO: la curva HF de referencia NO es un estante puro. Ajustando da 18 dB de
    // ganancia con el pote a "15" y la meseta se le aplana arriba (el '242 lleva detras
    // del EQ una etapa "HF FILTER" T13 con C43 68n + C44 3n3 + doble pote 10K LIN y
    // conmutador: CIRCUITO 11.2).  Por eso suelta la tolerancia a 4 dB y se anota como
    // trabajo futuro modelar T13 aparte (afectaría al "aire" del estante HF).
    CHECK(fabs((eH.mag(2000) - plH) + 8.0) < 4.5, "REF HF shelf +15: 2 kHz ~8 dB bajo meseta", eH.mag(2000)-plH, -8.0, 4.5);
    CHECK(fabs((eH.mag(5000) - plH) + 2.6) < 5.0, "REF HF shelf +15: 5 kHz ~2.6 dB bajo meseta", eH.mag(5000)-plH, -2.6, 5.0);
    // A/B de oido sin recompilar: XXL_EQ_PLAW=0 = comportamiento viejo (Q_rbj = Q_silk),
    // XXL_EQ_SHELF_1P=0 = estante RBJ de 2o orden.  Con esas leyes apagadas los checks
    // REF de arriba fallan a proposito: es la prueba de que la ley medida es la otra.
  }

  // ---- SESION 5: invariantes del ESTANTE de 1er orden (modelo nuevo) -------------
  //  (a) la MESETA vale la ganancia pedida, exacta, en todo el rango del dial y en
  //      los dos signos;  (b) el LADO LEJANO vuelve a 0.00 dB;  (c) la ESQUINA -3 dB
  //      cae en la frecuencia del dial;  (d) boost y corte son espejos en ganancia con
  //      las MISMAS esquinas (lo que la mesa hace y el estante RBJ clasico NO).
  {
    double worstPl = 0, worstFar = 0, worstCorr = 0, worstMirror = 0;
    double gl[6] = { 15, -15, 7, -7, 2, -2 };
    double fl[3] = { 30, 100, 450 }, fh[3] = { 1500, 5000, 16000 };
    for (int low = 1; low >= 0; --low)
      for (double g : gl)
        for (int k = 0; k < 3; ++k) {
          double fc = low ? fl[k] : fh[k];
          Eq e, em;
          EqBand *band = low ? &e.lf : &e.hf, *bandm = low ? &em.lf : &em.hf;
          band->gain = g;  band->freq = fc;  band->bell = false;
          band->lowShelf = (low != 0);
          bandm->gain = -g; bandm->freq = fc; bandm->bell = false;
          bandm->lowShelf = (low != 0);
          e.upd(); em.upd();
          double plat = low ? e.mag(2.0) : e.mag(0.48 * 44100.0); (void)plat;
          double far  = low ? e.mag(20000.0) : e.mag(20.0);
          double cor  = e.mag(fc);
          worstPl    = std::max(worstPl,    std::fabs(plat - g));
          worstFar   = std::max(worstFar,   std::fabs(far));
          // esquina: 2.0..3.2 dB por debajo de la meseta (depende de la ganancia)
          // valor ANALITICO en el dial: |H(fc)|^2 = (1+A^2)/2, A = 10^(|g|/20)
          double A = pow(10.0, fabs(g) / 20.0);
          double wantCorr = (g > 0 ? 1 : -1) * 10.0 * log10((1.0 + A * A) / 2.0);
          worstCorr  = std::max(worstCorr, std::fabs(cor - wantCorr));
          // espejo boost/cut con las mismas esquinas: mag(-g) = -mag(g)
          worstMirror = std::max(worstMirror, std::fabs(e.mag(fc * 2.0) + em.mag(fc * 2.0)));
        }
    CHECK(worstPl < 0.15,   "estante 1P: meseta = ganancia pedida (+-0.15 dB, todo el dial)", worstPl, 0, 0.15);
    CHECK(worstFar < 0.15,  "estante 1P: lado lejano vuelve a 0.00 dB", worstFar, 0, 0.15);
    CHECK(worstCorr < 0.05, "estante 1P: |H(dial)|^2=(1+A^2)/2 exacto en todo el dial", worstCorr, 0, 0.05);
    CHECK(worstMirror < 0.05, "estante 1P: boost/cut espejos con las MISMAS esquinas", worstMirror, 0, 0.05);
  }

  // ---- tabla de agresividad real: pico y ANCHO DE BANDA (-3 dB) al maximo --------
  printf("\n  tabla campana HMF @1 kHz, ganancia pedida +18 dB\n");
  printf("    %-6s %-9s %-9s\n", "Q", "pico dB", "BW -3dB oct");
  for (double q : {0.5, 1.0, 1.75, 2.5, 3.0}) {
    Eq e; e.hmf.gain = 18; e.hmf.freq = 1000; e.hmf.q = q; e.hmf.bell = true;
    e.hmf.qVar = true; e.upd();
    double pk = e.mag(1000), lo = 1000, hi = 1000;
    for (double f = 1000; f >= 20; f *= 0.99) if (e.mag(f) < pk - 3.0) { lo = f; break; }
    for (double f = 1000; f <= 20000; f *= 1.01) if (e.mag(f) < pk - 3.0) { hi = f; break; }
    printf("    %-6.2f %-9.2f %-9.2f\n", q, pk, log2(hi / lo));
  }

  // ---- F6.7 hombro overshoot/undershoot del estante (A/B XXL_EQ_SHELF_OS, ses 13)
  // Con el A/B apagado (defecto) la etapa OS debe ser IDENTIDAD; con XXL_EQ_SHELF_OS=0.05
  // pisa el hombro medido contra la traza bx242 (CALIBRACION 48): -0.75 dB en 2.4 fc (LF
  // boost), espejos el corte y el HF (fc/2.4), sin tocar mesetas ni campanas.
  {
    const double osf = eqShelfOs();
    const double SR = 44100;
    Eq e; e.lf.gain = 15; e.lf.freq = 100; e.lf.bell = false; e.lf.lowShelf = true; e.upd();
    if (osf <= 0.0) {
      double a, a20;
      e.lf.bq.response(240, SR, &a, nullptr);
      e.lf.bq.response(20000, SR, &a20, nullptr);
      CHECK(std::fabs(e.lf.mag(240, SR) - a) < 1e-9,
            "OS=0 (defecto): etapa hombro es identidad, estante intacto",
            e.lf.mag(240, SR), a, 1e-9);
      CHECK(std::fabs(e.lf.mag(20000, SR) - a20) < 1e-9,
            "OS=0: tambien identidad lejos de la esquina (20 kHz)",
            e.lf.mag(20000, SR), a20, 1e-9);
    } else {
      const double want = -osf * 15.0;                 // profundidad del peaking a 2.4 fc
      double pure;
      e.lf.bq.response(240, SR, &pure, nullptr);
      double droop = e.lf.mag(240, SR) - pure;
      CHECK(std::fabs(droop - want) < 0.15, "OS: LF shelf +15 hombro -0.75 dB en 2.4 fc",
            droop, want, 0.15);
      // La falda del peaking (Q=1) sesga la meseta ~-0.4 dB dentro de la zona de transicion
      // del propio estante (en 30 Hz, con fc 100); el ajuste contra la traza de bx incluye ya
      // ese sesgo (rms 0.25 dB).  Tolerancia 0.5 dB = "la meseta NO se destruye".
      double p20 = e.lf.mag(30, SR), p3k = e.lf.mag(3000, SR);
      CHECK(std::fabs(p20 - 15.0) < 0.5, "OS: LF shelf +15 meseta ~intacta (30 Hz, falda -0.4)", p20, 15, 0.5);
      CHECK(std::fabs(p3k) < 0.2, "OS: LF shelf +15 lado lejano intacto (3 kHz)", p3k, 0, 0.2);
      Eq ec; ec.lf.gain = -15; ec.lf.freq = 100; ec.lf.lowShelf = true; ec.upd();
      double pureC;
      ec.lf.bq.response(240, SR, &pureC, nullptr);
      double lift = ec.lf.mag(240, SR) - pureC;
      CHECK(std::fabs(lift + want) < 0.15, "OS: LF shelf -15 hombro espejo +0.75 dB", lift, -want, 0.15);
      Eq eh; eh.hf.gain = 15; eh.hf.freq = 8000; eh.hf.bell = false; eh.hf.lowShelf = false; eh.upd();
      double pureH;
      eh.hf.bq.response(8000 / 2.4, SR, &pureH, nullptr);
      double droopH = eh.hf.mag(8000 / 2.4, SR) - pureH;
      CHECK(std::fabs(droopH - want) < 0.15, "OS: HF shelf +15 hombro espejo en fc/2.4", droopH, want, 0.15);
      CHECK(std::fabs(eh.hf.mag(16000, SR) - 15.0) < 0.5, "OS: HF shelf +15 meseta ~intacta (16 kHz, falda -0.4)",
            eh.hf.mag(16000, SR), 15, 0.5);
      Eq eb; eb.lf.gain = 18; eb.lf.freq = 80; eb.lf.bell = true; eb.lf.q = 1.7; eb.upd();
      double pb;
      eb.lf.bq.response(80, SR, &pb, nullptr);
      CHECK(std::fabs(eb.lf.mag(80, SR) - pb) < 1e-9 && std::fabs(eb.lf.mag(80, SR) - 18.0) < 0.3,
            "OS: BELL no afectada (LF bell +18 en 80 Hz = 18)", eb.lf.mag(80, SR), 18, 0.3);
    }
  }

  printf(fails ? "\nprobe_eq: HAY FALLOS\n" : "\nprobe_eq: TODO OK\n");
  return fails;
}
