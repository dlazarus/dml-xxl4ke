// probe_atk.cpp — TIEMPO DE ATAQUE del compresor, en los dos modos (AUTO y FAST).
//
// Implementacion medida (src/dsp.h, Dyn::update):
//   detector RMS de un polo sobre la POTENCIA (tau 10 ms) -> "level" en dB
//   objetivo dC = (1 - 1/R) * softknee(level - thr), rodilla over-easy W = 6 dB
//   integrador grC += (dC - grC)*(1 - exp(-1/(tauA*sr))) con
//     FAST : tauA = 3 ms fija                       (ESPEC 7 "FAST = 3 ms por 20 dB")
//     AUTO : tauA = 30 - 27*min(s/3,1) ms, s = pendiente del frente en dB/ms
//
// Metricas (sin suponer un modelo):
//   t10/t50/t63/t90 : ms desde el escalon hasta el 10/50/63/90 % de la GR FINAL
//   tau dominante   : regresion de ln(1 - GR/GRfinal) en el tramo 20..95 % de la subida
//   retardo max     : max(dC_inst - grC) en dB (objetivo instantaneo real, detector replicado)
//   recuperacion    : ms tras el frente hasta que el retardo baja de 1 dB

#include "dsp.h"
#include "params.h"
#include <cstdio>
#include <cmath>
#include <vector>
#include <algorithm>
#include <cstdlib>

static int fails = 0;
static void CHECK(bool ok, const char *msg, double got, double want, double tol) {
  printf("  %-4s : %-54s got=%8.2f want=%8.2f (tol %.2f)\n", ok ? "ok" : "FALLO",
         msg, got, want, tol);
  if (!ok) fails = 1;
}

// aviso: desviacion respecto a la spec, INFORMATIVO (no cuenta como fallo).  La bateria
// bloquea lo que el codigo HACEMOS hoy; si algo degrada, el CHECK falla; si nunca llegamos
// a lo que promete la spec, esto lo grita en cada corrida.
static int warns = 0;
static void WARN(bool desvia, const char *msg, double got, double want) {
  if (!desvia) return;
  printf("  AVISO  : %-54s got=%8.2f spec=%8.2f\n", msg, got, want);
  ++warns;
}

static const double SR = 48000.0;
static const double FREQ = 1000.0;
static const double THR = -30.0;           // umbral en el dominio del detector (dBFS)
static const double LVL0 = THR - 20.0;     // estado previo: 20 dB por debajo

struct Trace {
  std::vector<double> gr, tgt;
  double finalGr = 0, t10 = 999, t50 = 999, t63 = 999, t90 = 999;
  double tau = 0;              // ms, constante dominante (solo modo exponencial)
  double rateMax = 0;          // dB/ms: la RAMPA de ataque realmente aplicada
  double msPer20 = 0;          // ms por 20 dB de GR  <-- como lo cifra SSL
  bool limited = false;        // true = la RAMPA de ataque es el cuello (maxLag > 1 dB)
  double maxLag = 0, catchUp = 999;
};

// lvl0Rel: nivel DE PARTIDA respecto al umbral (defecto -20, es decir desde abajo).
// Para medir la ley program-dependent hay que partir con el nivel YA ASENTADO (lvl0Rel > 0):
// una rampa que arranca del silencio es empinadura pura y dura (cualquier ataque desde el
// silencio lo es), y entonces el AUTO acierta al ir rapido.
static Trace run(bool fast, double dbAbove, double ratio, double rampMs = 0.0,
                 double lvl0Rel = -20.0) {
  Trace tr;
  const double lvl1 = THR + dbAbove;
  const double lvl0 = THR + lvl0Rel;
  Dyn d; d.reset();
  d.dynOn = true; d.cmpIn = true; d.expIn = false; d.expRange = 0;
  d.cmpThr = THR; d.ratio = ratio; d.cmpRel = 0.5; d.cmpFast = fast;

  const double kRms = 1.0 - exp(-1.0 / (0.010 * SR));    // detector replicado (misma mate)
  double rmsP = 0.0, levelPrev = -200.0;
  const int PRE = (int)(0.300 * SR), RAMP = (int)(rampMs * 1e-3 * SR), HOLD = (int)(0.600 * SR);
  const int N = (RAMP > 0 ? RAMP : 1) + HOLD;
  const double a0 = pow(10.0, lvl0 / 20.0), a1 = pow(10.0, lvl1 / 20.0);
  const double Rr = std::max(1.0, std::min(20.0, ratio)), W = 6.0;

  double ph = 0;
  for (int i = 0; i < PRE; ++i) {
    double x = a0 * sin(2 * M_PI * FREQ * ph / SR); ph += 1.0;
    d.update(x, SR);
    rmsP += kRms * (x * x - rmsP);
    levelPrev = 10.0 * log10(rmsP + 1e-12) + 3.0103;
  }
  for (int i = 0; i < N; ++i) {
    double a = a1;
    if (RAMP > 0 && i < RAMP) a = pow(10.0, (lvl0 + (lvl1 - lvl0) * ((double)i / RAMP)) / 20.0);
    double x = a * sin(2 * M_PI * FREQ * ph / SR); ph += 1.0;
    d.update(x, SR);
    rmsP += kRms * (x * x - rmsP);
    double lvl = 10.0 * log10(rmsP + 1e-12) + 3.0103;
    double xg = lvl - THR, f;
    if (xg <= -W / 2) f = 0; else if (xg >= W / 2) f = xg;
    else f = (xg + W / 2) * (xg + W / 2) / (2 * W);
    (void)levelPrev;                       // el objetivo instantaneo no depende de la pendiente
    levelPrev = lvl;
    tr.gr.push_back(d.grComp());
    tr.tgt.push_back((1.0 - 1.0 / Rr) * f);
  }

  // --- metricas ---
  double s = 0; int n = 0;
  for (size_t i = tr.gr.size() - (size_t)(0.050 * SR); i < tr.gr.size(); ++i) { s += tr.gr[i]; ++n; }
  tr.finalGr = s / n;
  auto tAt = [&](double fr) {
    double v = fr * tr.finalGr;
    for (size_t i = 0; i < tr.gr.size(); ++i) if (tr.gr[i] >= v) return (double)i / SR * 1000.0;
    return 999.0;
  };
  tr.t10 = tAt(0.10); tr.t50 = tAt(0.50); tr.t63 = tAt(0.63); tr.t90 = tAt(0.90);

  // tau dominante: recta de ln(1 - y) entre el 20 % y el 95 % de la GR final
  double sx = 0, sy = 0, sxy = 0, sxx = 0; int m = 0;
  for (size_t i = 0; i < tr.gr.size(); ++i) {
    double y = tr.gr[i] / tr.finalGr;
    if (y < 0.20 || y > 0.95) continue;
    double t = (double)i / SR * 1000.0, r = log(1.0 - y);
    sx += t; sy += r; sxy += t * r; sxx += t * t; ++m;
  }
  if (m > 8) { double slope = ((double)m * sxy - sx * sy) / ((double)m * sxx - sx * sx);
               if (slope < 0) tr.tau = -1.0 / slope; }

  // RAMPA de ataque aplicada: maximo de dGR/dt suavizado (~0.5 ms).  Como la GR sigue
  // min(objetivo, rampa), su pendiente nunca supera la del ataque -> esto ES la tasa.
  {
    const int K = (int)(0.0005 * SR);
    std::vector<double> sm(tr.gr.size(), 0.0);
    double acc = 0;
    for (size_t i = 0; i < tr.gr.size(); ++i) {
      acc += tr.gr[i];
      if ((int)i >= K) acc -= tr.gr[i - K];
      sm[i] = acc / (double)std::min(K + 1, (int)i + 1);
    }
    for (size_t i = 1; i < sm.size(); ++i) {
      double d = (sm[i] - sm[i - 1]) * SR / 1000.0;        // dB por ms
      if (d > tr.rateMax) tr.rateMax = d;
    }
    if (tr.rateMax > 1e-6) tr.msPer20 = 20.0 / tr.rateMax;
  }

  // retardo del integrador respecto a su objetivo, y cuando recupera
  for (size_t i = 0; i < tr.gr.size(); ++i) {
    double lag = tr.tgt[i] - tr.gr[i];
    if (lag > tr.maxLag) tr.maxLag = lag;
  }
  // Solo cuando el objetivo corre mas rapido que la GR la medida de la RAMPA es valida:
  // si no, lo que se mide es la subida del DETECTOR, no el ataque (pasa con pasos chicos).
  // `limited`: la RAMPA de ataque es el cuello (la GR va por detras del objetivo).  Si no,
  // msPer20 sigue siendo util como cota: es lo que mando (la demanda), y el ataque pudo mas.
  tr.limited = tr.maxLag > 0.5;
  bool rec = false;
  for (size_t i = 0; i < tr.gr.size(); ++i) {
    if (tr.tgt[i] - tr.gr[i] < 1.0 && !rec) { rec = true; tr.catchUp = (double)i / SR * 1000.0; }
    if (rec && tr.tgt[i] - tr.gr[i] >= 1.0) { rec = false; tr.catchUp = 999; }
  }
  return tr;
}

// End-to-end por el plugin: GR por bloques de 16 muestras (0.33 ms de resolucion).
static double endToEndT90(bool fast, double *grFinal) {
  static double pv[P_NPARAMS];
  for (int i = 0; i < P_NPARAMS; ++i) pv[i] = PARAM_DEFS[i].def;
  pv[P_EQ_IN] = 0; pv[P_LPF] = 0; pv[P_HPF] = 0; pv[P_DRIVE] = 0;
  pv[P_DYN_IN] = 1; pv[P_DYN_TO] = 0;                 // sidechain = la entrada
  pv[P_CMP_THR] = -20.0; pv[P_RATIO] = 4.0; pv[P_CMP_REL] = 0.5;
  pv[P_CMP_FATK] = fast ? 1.0 : 0.0;
  pv[P_EXP_RANGE] = 0.0; pv[P_EXP_THR] = -40.0;        // RANGE 0 = gate/expander inactivo
  static double iL[16], iR[16], oL[16], oR[16];
  double *ins[2] = {iL, iR}, *outs[2] = {oL, oR};
  const double aLo = pow(10.0, -45.0 / 20.0), aHi = pow(10.0, 0.0);   // -45 -> 0 dBFS (+20 sobre thr)
  double ph = 0;
  auto feed = [&](XxlDSP &x, double amp, int blocks) {
    for (int b = 0; b < blocks; ++b) {
      for (int i = 0; i < 16; ++i) { double v = amp * sin(2 * M_PI * FREQ * ph / SR); ph += 1.0;
                                     iL[i] = v; iR[i] = v; }
      x.process(ins, outs, 16);
    }
  };
  XxlDSP a; a.setSampleRate(SR); a.reset(); a.refresh(pv);
  feed(a, aLo, 900); feed(a, aHi, 400);
  *grFinal = a.grCompDb;
  XxlDSP e; e.setSampleRate(SR); e.reset(); e.refresh(pv);
  ph = 0; feed(e, aLo, 900);
  double t = 0, want = 0.90 * (*grFinal), got = 999.0;
  for (int b = 0; b < 600 && got == 999.0; ++b) {
    for (int i = 0; i < 16; ++i) { double v = aHi * sin(2 * M_PI * FREQ * ph / SR); ph += 1.0;
                                   iL[i] = v; iR[i] = v; }
    e.process(ins, outs, 16);
    t += 16.0 / SR * 1000.0;
    if (e.grCompDb >= want) got = t;
  }
  return got;
}

static void row(const char *lbl, const Trace &t) {
  printf("     %-18s %7.2f  %6.2f  %6.2f  %6.2f  %7.2f  %7.2f  %6.2f\n",
         lbl, t.finalGr, t.t10, t.t50, t.t90, t.rateMax, t.msPer20, t.maxLag);
}

int main() {
  printf("== probe_atk :: ATAQUE del compresor, AUTO y FAST ==\n");
  printf("   seno 1 kHz, umbral -30 dBFS, previo -50 dBFS; RATIO 4, RELEASE 0.5 s\n");
  printf("   columnas: GRfinal | t10 | t50 | t90 | RAMPA dB/ms | ms por 20 dB | retardo dB\n");
  printf("   SSL cifra el ataque como ms POR BLOQUE DE 20 dB de GR: FAST 3 ms, normal 30 ms\n");
  printf("   (program-dependent 3..30 ms segun la empinadura del frente, S6)\n");

  // A) escalon brusco de +20 dB sobre el umbral
  printf("\n  A) escalon BRUSCO +20 dB sobre el umbral\n");
  printf("     modo               GRfinal    t10     t50     t90   dB/ms  ms/20dB  retardo\n");
  Trace fa = run(true, 20.0, 4.0), au = run(false, 20.0, 4.0);
  row("FAST", fa); row("AUTO", au);
  CHECK(fa.finalGr > 14.0 && fa.finalGr < 16.0, "GR final = (1-1/4)*20 = 15 dB", fa.finalGr, 15.0, 1.0);
  CHECK(fabs(au.finalGr - fa.finalGr) < 0.8, "AUTO llega a la misma GR final que FAST",
        fabs(au.finalGr - fa.finalGr), 0.0, 0.8);
  // RAMPA: con un frente EMPINADO (escalon) la ley AUTO debe dar el rapido (3 ms/20 dB)
  CHECK(fabs(fa.msPer20 - 3.0) < 0.6, "FAST: 20 dB de GR en 3 ms (spec SSL)", fa.msPer20, 3.0, 0.6);
  CHECK(fabs(au.msPer20 - 3.0) < 0.8, "AUTO con frente empinado -> rapido (S6)", au.msPer20, 3.0, 0.8);
  CHECK(fa.t90 < 14.0, "FAST: 90% de la GR en menos de 14 ms", fa.t90, 9.9, 4.0);
  CHECK(au.t90 < 14.0, "AUTO frente empinado: 90% en menos de 14 ms", au.t90, 9.9, 4.0);
  CHECK(fa.maxLag < 5.0, "FAST: retardo maximo de la GR < 5 dB", fa.maxLag, 3.3, 2.0);
  WARN(fa.t90 > 6.0, "la cola del 90% la pone el detector RMS de 10 ms (average responding)",
       fa.t90, 6.0);

  // B) tamano del escalon: FAST constante, AUTO program-dependent
  printf("\n  B) empinadura del frente: tamano del escalon (dB sobre el umbral)\n");
  printf("     paso   FAST ms/20  AUTO ms/20  FAST t90  AUTO t90  AUTO retardo\n");
  printf("     (ms/20 dB = 20 / tasa de GR aplicada; manda la RAMPA o la DEMANDA)\n");
  double prevT90 = -1;
  for (double db : {3.0, 6.0, 10.0, 20.0, 30.0}) {
    Trace f = run(true, db, 4.0), a = run(false, db, 4.0);
    printf("     %+5.0f  %8.2f%s %9.2f%s  %9.2f  %9.2f  %11.2f\n", db,
           f.msPer20, f.limited ? "" : " *", a.msPer20, a.limited ? "" : " *",
           f.t90, a.t90, a.maxLag);
    // Invariante de la spec: la GR JAMAS sube mas rapido que 20 dB / 3 ms (mas tolerancia
    // numerica).  Si la ley se descontrolara, esto salta.
    CHECK(f.rateMax <= 20.0 / 3.0 * 1.15, "FAST: la RAMPA no supera 20 dB/3 ms (techo de spec)",
          f.rateMax, 6.67, 0.8);
    CHECK(a.rateMax <= 20.0 / 3.0 * 1.15, "AUTO: la RAMPA no supera 20 dB/3 ms (techo de spec)",
          a.rateMax, 6.67, 0.8);
    CHECK(prevT90 < 0 || a.t90 <= prevT90 + 1e-6, "AUTO: paso mayor -> 90%% antes (t90 decreciente)",
          a.t90, prevT90, 3.0);
    prevT90 = a.t90;
  }
  printf("     (* = el ataque NO es el cuello: el objetivo sube mas despacio que la rampa,\n"
         "         o sea que ahi lo que se mide es el detector RMS de 10 ms, no el ataque)\n");

  // C) EL TEST DE LA LEY PROGRAM-DEPENDENT: mismo cambio de nivel (+20 dB) con distinta
  //    EMPINADURA de frente.  S6: "a steep wavefront is met with a correspondingly fast
  //    attack; attack time decreases to meet gentler level changes".
  // C) EL TEST DE LA LEY PROGRAM-DEPENDENT: mismo nivel final, distinta EMPINADURA de
  //    frente.  S6: "a steep wavefront is met with a correspondingly fast attack; attack
  //    time decreases to meet gentler level changes".  Aqui hace falta RATIO ALTO: con la
  //    demanda (1-1/R)·nivel bastante mas empinada que la rampa, si no, el ataque no es el
  //    cuello y la GR simplemente sigue al objetivo (maxLag = 0 -> no hay nada que medir).
  printf("\n  C) LEY program-dependent: salida ASENTADA en umbral+2, sube +20 dB en N ms\n");
  printf("     (RATIO 10: la demanda es mas empinada que la rampa y el ataque es el cuello)\n");
  printf("   frente    AUTO ms/20  AUTO dB/ms  AUTO retardo  FAST retardo    AUTO t90\n");
  printf("   (ms/20 dB = 20 entre la tasa de GR aplicada; * = la GR iba por detras del\n");
  printf("    objetivo: ahi la tasa medida ES la del ataque; sin * la mandaba la demanda)\n");
  double softR = 0, hardR = 0, prevMs = -1;
  for (double r : {1.0, 2.0, 5.0, 10.0, 20.0}) {
    Trace f = run(true, 22.0, 10.0, r, 2.0), a = run(false, 22.0, 10.0, r, 2.0);
    printf("  %5.0f ms  %11.2f%s %11.2f %13.2f %13.2f %11.2f\n", r,
           a.msPer20, a.limited ? "" : " *", a.rateMax, a.maxLag, f.maxLag, a.t90);
    CHECK(a.rateMax <= 20.0 / 3.0 * 1.15, "AUTO respeta el techo rapido de la spec", a.rateMax, 6.67, 0.8);
    CHECK(f.maxLag <= a.maxLag + 0.01, "FAST nunca se retrasa MAS que AUTO", f.maxLag - a.maxLag, 0.0, 0.5);
    CHECK(a.msPer20 >= prevMs - 1e-6, "frente mas suave -> GR mas lenta (monotono)",
          a.msPer20, prevMs, 2.0);
    prevMs = a.msPer20;
    CHECK(a.rateMax >= 20.0 / 30.0 * 0.85, "nunca por debajo del suelo LENTO de la spec (30 ms)",
          a.rateMax, 0.667, 0.1);
    if (r <= 1.0) hardR = a.msPer20;
    if (r >= 20.0) softR = a.msPer20;
  }
  printf("   frente empinado %.2f ms/20 dB   <->   frente suave %.2f ms/20 dB\n", hardR, softR);
  CHECK(hardR > 2.5 && hardR < 5.0, "frente empinado: AUTO ataca a ~3 ms/20 dB (S6)", hardR, 3.1, 1.9);
  CHECK(softR > 15.0 && softR < 33.0, "frente suave: AUTO va al suelo de ~30 ms/20 dB", softR, 24.0, 9.0);
  CHECK(softR > 4.0 * hardR, "la ley barre el rango 3..30 ms de la mesa (S6)",
        softR / (hardR + 1e-9), 6.6, 2.5);
  printf("   (con RATIO bajo la demanda es tan suave que la GR la sigue sin retraso: ahi el\n");
  printf("    ataque no es el cuello y no hay nada que medir, por eso se usa RATIO 10)\n");

  // D) el RATIO cambia la profundidad, no la constante (en FAST)
  printf("\n  D) RATIO: cambia la GR final, no la RAMPA de ataque (FAST)\n");
  for (double r : {2.0, 4.0, 10.0}) {
    Trace t = run(true, 20.0, r);
    printf("     RATIO %4.1f   GRfinal %6.2f dB   %5.2f ms/20dB   t90 %6.2f ms\n",
           r, t.finalGr, t.msPer20, t.t90);
    CHECK(fabs(t.msPer20 - fa.msPer20) < 0.6, "la RAMPA es independiente del RATIO",
          t.msPer20, fa.msPer20, 0.6);
  }

  // G) BALISTICA del DETECTOR y FAST real.  Con la media de 10 ms (supuesto nuestro, no un
  //    valor trazado: en el AD536 la media la fija solo CAV, "time constant = 25 ms per uF")
  //    la rampa de 3 ms queda TAPADA por la deteccion y FAST suena igual que NORMAL.
  //    XXL_CMP_DET_FAST acorta la balistica SOLO con el boton FAST: la rampa manda de verdad.
  printf("\n  G) BALISTICA del detector y FAST real (XXL_CMP_DET_FAST)\n");
  printf("   det. FAST      FAST t90  FAST ms/20  FAST retardo  AUTO t90 (10 ms)\n");
  const char *detWas = getenv("XXL_CMP_DET_FAST");          // se restaura al terminar (E usa
  char detSave[64]; if (detWas) snprintf(detSave, sizeof detSave, "%s", detWas);  // el mismo modo)
  double t90f1 = 0;
  for (int k = 0; k < 5; ++k) {
    const char *d = (const char*[]){"", "4", "2", "1", "0.3"}[k];
    if (d[0]) setenv("XXL_CMP_DET_FAST", d, 1); else unsetenv("XXL_CMP_DET_FAST");
    Trace fs = run(true, 20.0, 4.0), au = run(false, 20.0, 4.0);
    printf("  %-13s %9.2f %11.2f %13.2f %13.2f\n",
           d[0] ? d : "10 (defecto)", fs.t90, fs.msPer20, fs.maxLag, au.t90);
    CHECK(fs.msPer20 > 2.5 && fs.msPer20 < 3.8, "la RAMPA sigue en 3 ms/20 dB (eso no cambia)",
          fs.msPer20, 3.1, 0.7);
    if (k == 3) { t90f1 = fs.t90;
      CHECK(fs.t90 < 5.0, "con detector de 1 ms el FAST llega al 90%% en < 5 ms", fs.t90, 3.6, 1.4);
      // El retardo maximo ante un ESCALON no puede ser 0: la rampa de 6,67 dB/ms tarda
      // 15 dB / 6,67 = 2,25 ms en alcanzar el objetivo, y eso son ~2,7 dB de cola.  Lo que
      // cambia con el detector es CUANDO llega (t90), no ese deficit de la rampa.
      CHECK(fs.maxLag < 3.0, "cola de la rampa ante escalon < 3 dB (es la rampa el cuello)",
            fs.maxLag, 2.7, 0.6);
      CHECK(au.t90 > 8.0, "NORMAL conserva su media de 10 ms", au.t90, 9.9, 2.0);
    }
  }
  if (detWas) setenv("XXL_CMP_DET_FAST", detSave, 1); else unsetenv("XXL_CMP_DET_FAST");
  printf("   NORMAL (media 10 ms) t90 %.2f ms  ->  FAST con detector 1 ms t90 %.2f ms\n",
         run(false, 20.0, 4.0).t90, t90f1);
  printf("   la GR FINAL no cambia con la balistica (es la misma ley en regimen permanente);\n");
  printf("   lo que cambia es CUANDO llega: por eso es un botador de escucha, no de spec.\n");

  // E) cotejo end-to-end por XxlDSP::process()
  printf("\n  E) end-to-end por el plugin (bloques de 16 muestras = 0.33 ms)\n");
  double g1 = 0, g2 = 0;
  double eFa = endToEndT90(true, &g1), eAu = endToEndT90(false, &g2);
  printf("     FAST: GRfinal %.2f dB   t90 %.2f ms   [Dyn aislado %.2f ms]\n", g1, eFa, fa.t90);
  printf("     AUTO: GRfinal %.2f dB   t90 %.2f ms   [Dyn aislado %.2f ms]\n", g2, eAu, au.t90);
  CHECK(fabs(eFa - fa.t90) < 3.0, "plugin y bloque aislado coinciden (FAST)", eFa, fa.t90, 3.0);
  CHECK(fabs(eAu - au.t90) < 4.0, "plugin y bloque aislado coinciden (AUTO)", eAu, au.t90, 4.0);
  CHECK(eFa < 14.0 && eAu < 14.0, "en el plugin el 90% llega antes de 14 ms (cola=detector)",
        std::max(eFa, eAu), 10.0, 4.0);

  printf("\n  == contra la spec real (CIRCUITO 11.3 / ESPEC 7) ==\n");
  printf("     FAST : spec \"3 ms por 20 dB de GR\".  Medido %.2f ms/20 dB (%.2f dB/ms)  OK\n",
         fa.msPer20, fa.rateMax);
  printf("     AUTO : spec program-dependent 3..30 ms.  Medido %.2f ms/20 dB con frente\n", hardR);
  printf("            empinado y %.2f ms/20 dB con frente suave (x%.1f): la red de pendiente\n",
         softR, softR / (hardR + 1e-9));
  printf("            T4 BC212 SI abre.  Antes de arreglar: 30 ms clavados con cualquier frente.\n");
  printf("     Cola : el 90%% de la GR tarda %.1f ms incluso en FAST.  Eso lo pone el detector\n", fa.t90);
  printf("            RMS de 10 ms (average responding: AD536J + R7 36K + C), que en la mesa\n");
  printf("            real va delante del VCA igual.  La cifra de 3 ms es la RED DE CARGA.\n");
  printf("     (%d aviso(s): desviaciones informativas, no fallos)\n", warns);
  printf(fails ? "\nprobe_atk: HAY FALLOS\n" : "\nprobe_atk: TODO OK\n");
  return fails;
}
