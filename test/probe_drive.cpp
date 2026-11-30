// probe_drive — saturacion DRIVE propia (F2.3): asimetrica con dominance de
// IMPARES (mas 3er/5o que el Neve, que es predominantemente par), mas peso de
// Graves (estante +6·drive dB a 150 Hz antes del clipper), ganancia de pequena
// senal = 1, y OS x4 sin alias audible.
#include "dsp.h"
#include <cstdio>
#include <cmath>
#include <vector>
#include <algorithm>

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

// modelo de DRIVE activo (los CHECK esperan cosas distintas segun cual)
static bool znr = driveZener();
static bool norm = driveNormMap();
static double zg = driveZg();
static double zcalProbe() {
  double gmax = pow(10.0, driveZg() / 20.0);
  return 1.0 / DriveStage::zenerLaw(gmax, driveZk(), driveZw());
}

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
    if (znr)
      // el par de zener en antiparalelo es SIMETRICO: el 2o armonico no existe
      CHECK(h2db < -80.0, "zener simetrico: sin 2o armonico (< -80 dB)", h2db, -300, 80);
    else
      CHECK(h2db > -60.0 && h2db < -18.0, "tanh+c2: par presente pero moderado (-60..-18)",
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
    if (znr && driveLfDb() <= 0.0)
      // el 82E149 NO tiene estante LF delante del clipper: el recorte es igual de duro
      // en graves y agudos.  La diferencia que queda la producen los LP anti-alias de
      // 20 kHz (que tumban los armonicos de una senal de 5 kHz), no el modelo.
      CHECK(fabs(rLo - rHi) < 12.0, "zener: recorte SIN sesgo LF (|THD_100 - THD_5k| < 12)",
            fabs(rLo - rHi), 6, 8);
    else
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
    if (znr && norm) {
      // mapa `norm`: la ganancia de senal pequena es EXACTAMENTE 1 (el pote solo
      // baja el umbral del zener, no anade ganancia).  Con -30 dBFS y umbral a
      // -27 dBFS apenas se recorta -> fundamental ~0 dB.
      CHECK(g > -1.5 && g < 1.5, "zener+norm: ganancia de senal pequena = 0 dB", g, 0.0, 1.5);
    } else if (znr) {
      // mapa `phys`: el pote anade la ganancia cruda del previo (hasta +ZG dB)
      CHECK(fabs(g - 20 * log10(pow(10.0, zg / 20.0) * zcalProbe())) < 1.5,
            "zener+phys: ganancia = ganancia del previo", g, zg, 2.0);
    } else {
      // el estante LF (+6·drive dB a 150 Hz) esta en transicion a 99.6 Hz
      CHECK(g > 3.0 && g < 7.0, "tanh: ganancia de senal pequena = estante LF (~+5 dB)",
            g, 5.0, 2.0);
    }
  }

  // G) NIVEL del fundamental con el DRIVE, entrada fija.  El modelo tanh(k x)/k tiene
  // ganancia unitaria en senal PEQUENA pero COMPIME la senal grande: al subir el pote
  // baja el nivel de salida (por eso el techo medido era -10.7 dBFS).  La tabla deja
  // visto cuanto, y sirve para ajustar XXL_DRIVE_MK (make-up) en la escucha.
  {
    const double ins[3] = { -18.0, -12.0, -6.0 };
    printf("\n  nivel del FUNDAMENTAL (dBFS) con el DRIVE (seno coherente 100 Hz)\n");
    printf("    entrada   drive 0.00   0.25    0.50    0.75    1.00\n");
    double drop1 = 0, prev0 = 0, row0[5];
    for (int r = 0; r < 3; ++r) {
      double amp = pow(10.0, ins[r] / 20.0);
      for (int i = 0; i < 5; ++i) {
        double dr = 0.25 * i;
        XxlDSP d; d.setSampleRate(sr); d.reset(); base(dr, dr > 0); d.refresh(pv);
        auto o = run(d, amp, 37);
        row0[i] = 20 * log10(goertzel(o.data(), N, 37) + 1e-12);
      }
      printf("   %+6.1f    ", ins[r]);
      for (int i = 0; i < 5; ++i) printf(" %8.2f", row0[i]);
      printf("   (caida a drive 1: %+.2f dB)\n", row0[4] - row0[0]);
      double worstUp = 0, worstDn = 0;
      for (int i = 1; i < 5; ++i) {
        worstUp = std::max(worstUp, row0[i] - row0[i - 1]);
        worstDn = std::max(worstDn, row0[i - 1] - row0[i]);
      }
      if (r < 2 && znr && !norm) {
        // mapa `phys` (circuito crudo): el pote ANADE ganancia antes del limitador, como
        // el LINE TRIM real.  El nivel SUBE hasta que el zener lo aplana (~0 dBFS).
        CHECK(worstDn <= 0.05, "zener+phys: el nivel solo SUBE con el pote", worstDn, 0, 0.05);
        CHECK(row0[4] - row0[0] > 8.0, "zener+phys: el pote a tope sube > 8 dB (ganancia)",
              row0[4] - row0[0], 17.5, 8.0);
        CHECK(row0[4] < 2.0, "zener+phys: el techo del zener sostiene ~0 dBFS", row0[4], 0.5, 2.0);
      } else if (r < 2 && znr) {
        // El zener es un LIMITADOR: por encima del umbral la energia del fundamental se
        // va a los armonicos TAMBIEN a nivel bajo (el pote baja el umbral).  Caida
        // monotona y acotada.
        CHECK(worstUp <= 0.05, "zener: nivel bajo -> caida monotona con el DRIVE", worstUp, 0, 0.05);
        CHECK(row0[0] - row0[4] > 2.0 && row0[0] - row0[4] < 20.0,
              "zener: a -18 dBFS el drive 1 baja 2..20 dB", row0[0] - row0[4], 10, 9);
      } else if (r < 2) {
        // modelo tanh: a nivel bajo MANDA EL ESTANTE LF (+6 dB·drive): el nivel SUBE
        CHECK(fabs(row0[4] - row0[0]) < 3.0, "tanh: el drive mueve < 3 dB a nivel bajo",
              fabs(row0[4] - row0[0]), 2.0, 1.0);
      } else if (znr && !norm) {
        CHECK(worstDn <= 0.05, "zener+phys (nivel alto): el nivel no baja", worstDn, 0, 0.05);
        CHECK(row0[4] < 2.0, "zener+phys (nivel alto): techo ~0 dBFS", row0[4], 1.2, 2.0);
      } else {
        // modelo tanh / zener+norm: a nivel alto manda la compresion: caida MONOTONA
        CHECK(worstUp <= 0.05, "nivel alto: caida monotona con el DRIVE", worstUp, 0, 0.05);
        CHECK(row0[0] - row0[4] > 3.0, "nivel alto (-6 dBFS): el drive 1 baja > 3 dB",
              row0[0] - row0[4], 7.6, 4.0);
      }
      if (r == 1) { drop1 = row0[0] - row0[4]; prev0 = row0[0]; }
    }
    if (znr && !norm) {
      printf("    nota: mapa `phys` = ganancia + limitacion CRUDA del 82E149 (el nivel sube\n"
             "          hasta el techo del zener, como meter LINE TRIM en la mesa real)\n");
    } else {
      CHECK(drop1 > 1.0, "a -12 dBFS el drive 1 comprime > 1 dB (es parte del sonido)", drop1, 2.1, 1.5);
      CHECK(drop1 < (znr ? 20.0 : 12.0), "la caida de nivel no es exagerada", drop1, 2.1, 10.0);
    }
    if (znr)
      printf("    nota: el zener es limitador -> el fundamental cae mas que con el tanh;\n"
             "          para A/B honesto por oido sube el make-up: XXL_DRIVE_MK=10\n");
    (void)prev0;
  }

  // H) PERFIL armonico segun el pote (lo que se oye en 0.5-1.0): THD y reparto par/impres
  {
    printf("\n  perfil armonico a 100 Hz, entrada -12 dBFS  (RMS = sonoridad real)\n");
    printf("    drive    THD      H2      H3      H5    impares-par   RMS dBFS\n");
    for (int i = 1; i <= 4; ++i) {
      double dr = 0.25 * i;
      XxlDSP d; d.setSampleRate(sr); d.reset(); base(dr, true); d.refresh(pv);
      auto o = run(d, 0.2512, 37);
      double h1 = goertzel(o.data(), N, 37);
      double h2 = goertzel(o.data(), N, 74), h3 = goertzel(o.data(), N, 111), h5 = goertzel(o.data(), N, 185);
      double thd = 0; for (int h = 2; h <= 8; ++h) thd += goertzel(o.data(), N, 37 * h);
      double rms = 0; for (double v : o) rms += v * v;
      rms = 20 * log10(sqrt(rms / (double)o.size()) + 1e-12);
      printf("    %4.2f   %+7.2f %+7.2f %+7.2f %+7.2f %+9.2f  %+8.2f\n", dr,
             20 * log10(thd / h1), 20 * log10(h2 / h1), 20 * log10(h3 / h1), 20 * log10(h5 / h1),
             20 * log10((h3 + h5) / (h2 + 1e-12)), rms);
    }
  }

  // ---- I) SIMETRIA L/R del DRIVE con el pote MOVIDO EN CALIENTE ------------------
  // Bug reportado por el usuario (sesion 6): «funciona bien en el canal izquierdo, pero
  // no en el derecho; comportamiento desigual entre canales».  Causa:
  //    bool dOn = ch[0].drive.advance(sr) || ch[1].drive.advance(sr);
  // advance() tiene efecto secundario (sube la rampa y reconfigura los filtros del
  // canal) y el `||` CORTA EN CORTO: si el canal 0 decia "sí", el canal 1 no avanzaba
  // nunca su rampa y se quedaba con el DRIVE del valor anterior.  Como el primer
  // refresh() fija el valor sin rampa, los probes de la A..H (que configuran una sola
  // vez antes de procesar) NO lo veian: solo aparece al mover el pote CON audio
  // sonando, o sea el caso real de mezclar.
  {
    const int M = 1024;
    static double iL[M], iR[M], oL[M], oR[M];
    double *ins[2] = { iL, iR };
    double *outs[2] = { oL, oR };
    static double ph = 0;
    XxlDSP dsp; dsp.setSampleRate(sr); dsp.reset();
    base(0.0, true); dsp.refresh(pv);

    // misma senal en L y R; devuelve la mayor diferencia |L-R| de los bloques
    auto feedSym = [&](int blocks) {
      double maxDiff = 0;
      for (int b = 0; b < blocks; ++b) {
        for (int i = 0; i < M; ++i) {
          double t = (ph++) / sr;
          double sg = 0.35 * sin(2 * M_PI * 129.1 * t) + 0.18 * sin(2 * M_PI * 1161.0 * t);
          iL[i] = sg; iR[i] = sg;
        }
        dsp.process(ins, outs, M);
        for (int i = 0; i < M; ++i) maxDiff = std::max(maxDiff, fabs(oL[i] - oR[i]));
      }
      return maxDiff;
    };

    feedSym(4);                              // arranque con el pote en 0 (OFF)
    const double pots[6] = { 0.75, 0.40, 1.00, 0.20, 0.00, 0.90 };
    for (double d : pots) {
      base(d, true); dsp.refresh(pv);        // el usuario MUEVE el pote con audio sonando
      double diff = feedSym(8);              // 8 bloques = 172 ms >> rampa de 6 ms
      char msg[96];
      snprintf(msg, sizeof msg, "Drive L=R con el pote movido en caliente (%.2f)", d);
      CHECK(diff < 1e-12, msg, diff, 0, 1e-12);
      if (diff >= 1e-12) {                   // diagnostico: cuanto se diferencia R de L
        double pkL = 0, pkR = 0;
        for (int i = 0; i < M; ++i) { pkL = std::max(pkL, fabs(oL[i])); pkR = std::max(pkR, fabs(oR[i])); }
        printf("       (L peak=%.4f  R peak=%.4f  -> R se queda sin el drive pedido)\n", pkL, pkR);
      }
    }

    // El DRIVE tiene que estar DE VERDAD activo en los dos canales (no solo "igual"):
    // tono coherente 129.1 Hz a drive 0.90, H3 medido por Goertzel en cada canal.
    {
      XxlDSP d2; d2.setSampleRate(sr); d2.reset();
      base(0.0, true); d2.refresh(pv);       // se ARRANCA sin drive y el pote se sube
      std::vector<double> aL, aR;            // DESPUES de estar sonando (el caso real,
      static double p2 = 0;                  // y el unico que ejercita la rampa del pote)
      for (int b = 0; b < 6; ++b) {
        for (int i = 0; i < M; ++i) {
          double sg = 0.30 * sin(2 * M_PI * 129.1 * (p2++) / sr);
          iL[i] = sg; iR[i] = sg;
        }
        d2.process(ins, outs, M);
      }
      base(0.90, true); d2.refresh(pv);      // <- pote subido en caliente
      for (int b = 0; b < 24; ++b) {         // DC-blocker y estante LF asentados
        for (int i = 0; i < M; ++i) {
          double sg = 0.30 * sin(2 * M_PI * 129.1 * (p2++) / sr);
          iL[i] = sg; iR[i] = sg;
        }
        d2.process(ins, outs, M);
      }
      for (int i = 0; i < M; ++i) { aL.push_back(oL[i]); aR.push_back(oR[i]); }
      double h1L = goertzel(aL.data(), M, 3), h3L = goertzel(aL.data(), M, 9);
      double h1R = goertzel(aR.data(), M, 3), h3R = goertzel(aR.data(), M, 9);
      double d3L = 20 * log10(h3L / h1L), d3R = 20 * log10(h3R / h1R);
      printf("    drive 0.90 en L y R con la MISMA senal: H3(L)=%+.2f dB  H3(R)=%+.2f dB\n", d3L, d3R);
      CHECK(fabs(d3L - d3R) < 0.05, "H3 identico en L y R tras subir el pote en caliente",
            fabs(d3L - d3R), 0, 0.05);
      CHECK(d3R > -25.0, "el DRIVE esta ACTIVO en el canal derecho (H3 presente)", d3R, -12, 25);
    }

    // Independencia de canales: R en silencio tiene que salir EXACTAMENTE 0 con drive puesto
    {
      XxlDSP d3; d3.setSampleRate(sr); d3.reset();
      base(0.85, true); d3.refresh(pv);
      double pkR = 0;
      static double p3 = 0;
      for (int b = 0; b < 8; ++b) {
        for (int i = 0; i < M; ++i) {
          double t = (p3++) / sr;
          iL[i] = 0.45 * sin(2 * M_PI * 129.1 * t);
          iR[i] = 0;
        }
        d3.process(ins, outs, M);
        for (int i = 0; i < M; ++i) pkR = std::max(pkR, fabs(oR[i]));
      }
      CHECK(pkR == 0.0, "canal derecho en silencio sigue en silencio (el drive no mezcla)", pkR, 0, 0);
    }
  }

  // J) UMBRAL DURO del zener (lo que lo diferencia del tanh): por DEBAJO del umbral el par
  //    no conduce -> NO hay distorsion absolutamente; por ENCIMA recorta duro.  El umbral
  //    BAJA con el pote: umbral(dBFS) = 20log10(ZK / 10^(ZG*d/20)).
  if (znr) {
    double thr = 20 * log10(driveZk() / pow(10.0, driveZg() / 20.0));
    printf("\n  umbral del zener con el pote a tope: %.1f dBFS\n", thr);
    XxlDSP a; a.setSampleRate(sr); a.reset(); base(1.0, true); a.refresh(pv);
    auto oa = run(a, 0.01, 37);                 // -40 dBFS: por DEBAJO del umbral
    double h1a = goertzel(oa.data(), N, 37), tha = 0;
    for (int h = 2; h <= 8; ++h) tha += goertzel(oa.data(), N, 37 * h);
    double thA = 20 * log10(tha / h1a + 1e-12);
    printf("       -40 dBFS drive 1.0 -> THD %.1f dB   (silencio digital: el par no conduce)\n", thA);
    CHECK(thA < -100.0, "zener: bajo umbral NO distorsiona (< -100 dB)", thA, -201, 100);
    XxlDSP b; b.setSampleRate(sr); b.reset(); base(1.0, true); b.refresh(pv);
    auto ob = run(b, 0.1, 37);                   // -20 dBFS: por ENCIMA
    double h1b = goertzel(ob.data(), N, 37), thb = 0;
    for (int h = 2; h <= 8; ++h) thb += goertzel(ob.data(), N, 37 * h);
    double thB = 20 * log10(thb / h1b + 1e-12);
    printf("       -20 dBFS drive 1.0 -> THD %.1f dB   (recorte duro, impares)\n", thB);
    CHECK(thB > -20.0, "zener: sobre umbral recorta duro (> -20 dB)", thB, -13, 10);
    CHECK(thA < -60.0 && thB > thA + 60.0,
          "la discontinuidad del umbral existe (salto > 60 dB entre bajo/sobre umbral)",
          thB - thA, 188, 60);
  }

  // H) OS conmutable por P_OS (opcion 2, 2-dic): el boton del logo APOLO manda de verdad.
  // On  = DRIVE a x4 con anti-alias 20 kHz: el 3er armonico de 10 kHz (30 kHz) llega muy
  //         atenuado al bajar (transicion 20-24 kHz del LP) -> imagen en 18 kHz <= -20 dB rel.
  // Off = etapa DIRECTA a 48 kHz: 30 kHz pliega a 18 kHz sin filtro -> alias claro.
  {
    const double srA = 48000.0; const int NA = 4800;   // bin 10 Hz: H1=1000, alias=1800
    static double bufL[NA], bufR[NA], oL[NA], oR[NA];
    auto meas = [&](int osOn, double *h1, double *h18) {
      XxlDSP d; d.setSampleRate(srA); d.reset();
      base(1.0, true); pv[P_OS] = osOn; d.refresh(pv);
      double *ins[2] = { bufL, bufR };      // ESTEREO: XxlDSP lee siempre in[0] y in[1]
      double *outs[2] = { oL, oR };
      for (int pass = 0; pass < 3; ++pass) {
        for (int i = 0; i < NA; ++i) {
          double sg = 0.95 * sin(2 * M_PI * 10000.0 * ((double)(pass * NA + i) / srA));
          bufL[i] = sg; bufR[i] = sg;
        }
        d.process(ins, outs, NA);
      }
      *h1 = goertzel(oL, NA, 1000); *h18 = goertzel(oL, NA, 1800);
    };
    double h1a, h18a, h1b, h18b;
    meas(1, &h1a, &h18a);
    meas(0, &h1b, &h18b);
    double onRel  = 20 * log10(h18a / h1a + 1e-12);
    double offRel = 20 * log10(h18b / h1b + 1e-12);
    printf("\n  H) OS conmutable (10 kHz a -0.4 dBFS, drive 1.0; el 3er armonico 30 kHz pliega a 18 kHz)\n");
    printf("     OS x4 (logo ON):  18 kHz rel H1 = %+6.1f dB   (anti-alias 20 kHz)\n", onRel);
    printf("     OS x1 (logo OFF): 18 kHz rel H1 = %+6.1f dB   (directo, alias sin filtrar)\n", offRel);
    CHECK(offRel > onRel + 10.0, "OS off deja PASAR mas alias que OS on (> 10 dB de diferencia)",
          offRel - onRel, 0, 10);
    CHECK(onRel <= -20.0, "OS on mantiene la imagen de 18 kHz <= -20 dB rel H1", onRel, -25.8, 8);
  }

  printf(fails ? "\nprobe_drive: HAY FALLOS\n" : "\nprobe_drive: TODO OK\n");
  return fails;
}
