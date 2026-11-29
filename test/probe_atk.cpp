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
  double tau = 0, maxLag = 0, catchUp = 999;
};

static Trace run(bool fast, double dbAbove, double ratio, double rampMs = 0.0) {
  Trace tr;
  const double lvl1 = THR + dbAbove;
  Dyn d; d.reset();
  d.dynOn = true; d.cmpIn = true; d.expIn = false; d.expRange = 0;
  d.cmpThr = THR; d.ratio = ratio; d.cmpRel = 0.5; d.cmpFast = fast;

  const double kRms = 1.0 - exp(-1.0 / (0.010 * SR));    // detector replicado (misma mate)
  double rmsP = 0.0, levelPrev = -200.0;
  const int PRE = (int)(0.300 * SR), RAMP = (int)(rampMs * 1e-3 * SR), HOLD = (int)(0.600 * SR);
  const int N = (RAMP > 0 ? RAMP : 1) + HOLD;
  const double a0 = pow(10.0, LVL0 / 20.0), a1 = pow(10.0, lvl1 / 20.0);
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
    if (RAMP > 0 && i < RAMP) a = pow(10.0, (LVL0 + (lvl1 - LVL0) * ((double)i / RAMP)) / 20.0);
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

  // retardo del integrador respecto a su objetivo, y cuando recupera
  for (size_t i = 0; i < tr.gr.size(); ++i) {
    double lag = tr.tgt[i] - tr.gr[i];
    if (lag > tr.maxLag) tr.maxLag = lag;
  }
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
  printf("     %-18s %7.2f  %6.2f  %6.2f  %6.2f  %6.2f  %7.2f  %7.1f\n",
         lbl, t.finalGr, t.t10, t.t50, t.t90, t.tau, t.maxLag, t.catchUp);
}

int main() {
  printf("== probe_atk :: ATAQUE del compresor, AUTO y FAST ==\n");
  printf("   seno 1 kHz, umbral -30 dBFS, previo -50 dBFS; RATIO 4, RELEASE 0.5 s\n");
  printf("   columnas: GRfinal | t10 | t50 | t90 | tau dominante | retardo max dB | recup ms\n");

  // A) escalon brusco de +20 dB sobre el umbral
  printf("\n  A) escalon BRUSCO +20 dB sobre el umbral\n");
  printf("     modo               GRfinal    t10     t50     t90      tau   retardo  recup\n");
  Trace fa = run(true, 20.0, 4.0), au = run(false, 20.0, 4.0);
  row("FAST", fa); row("AUTO", au);
  CHECK(fa.finalGr > 14.0 && fa.finalGr < 16.0, "GR final = (1-1/4)*20 = 15 dB", fa.finalGr, 15.0, 1.0);
  CHECK(fabs(au.finalGr - fa.finalGr) < 0.8, "AUTO llega a la misma GR final que FAST",
        fabs(au.finalGr - fa.finalGr), 0.0, 0.8);
  CHECK(fa.tau > 5.0 && fa.tau < 9.0, "FAST: tau dominante medida 5..9 ms", fa.tau, 6.6, 2.0);
  CHECK(fa.t90 > 10.0 && fa.t90 < 20.0, "FAST: 90% en 10..20 ms", fa.t90, 14.5, 5.0);
  CHECK(au.tau > fa.tau + 15.0, "AUTO: tau dominante mucho mayor que FAST", au.tau - fa.tau, 23.0, 5.0);
  CHECK(au.tau > 25.0 && au.tau <= 31.0, "AUTO: tau medida 25..31 ms (techo de la spec)", au.tau, 29.5, 3.0);
  CHECK(au.t90 < 75.0, "AUTO: 90% por debajo de 75 ms", au.t90, 64.0, 11.0);
  CHECK(fa.t90 < au.t90, "FAST llega antes al 90 % que AUTO", au.t90 - fa.t90, 49.0, 15.0);
  WARN(fa.tau > 4.0, "FAST: lo medido va por detras del 3 ms de la spec (detector 10 ms)", fa.tau, 3.0);
  WARN(fa.t90 > 8.0, "FAST: el 90% real no son los 3 ms de catalogo", fa.t90, 3.0);

  // B) tamano del escalon: FAST constante, AUTO program-dependent
  printf("\n  B) segun el tamano del escalon (dB sobre el umbral)\n");
  printf("     paso   FAST tau   AUTO tau   FAST t90   AUTO t90   AUTO retardo\n");
  for (double db : {6.0, 10.0, 20.0, 30.0}) {
    Trace f = run(true, db, 4.0), a = run(false, db, 4.0);
    printf("     %+5.0f  %8.2f  %9.2f  %9.2f  %9.2f  %11.2f\n",
           db, f.tau, a.tau, f.t90, a.t90, a.maxLag);
    CHECK(f.tau > 4.0 && f.tau < 11.0, "FAST: tau dentro de 4..11 ms en todo el rango", f.tau, 7.0, 3.5);
    CHECK(a.tau > 25.0 && a.tau <= 31.0, "AUTO: tau clavada cerca del techo de 30 ms", a.tau, 29.5, 4.0);
  }
  { Trace s = run(false, 6.0, 4.0), b = run(false, 30.0, 4.0);
    printf("     AUTO: paso suave tau=%.2f ms   paso bruto tau=%.2f ms  (diferencia %.2f ms)\n",
           s.tau, b.tau, s.tau - b.tau);
    CHECK(s.tau >= b.tau, "AUTO: un paso suave NUNCA es mas rapido que uno bruto", s.tau - b.tau, 1.0, 3.0);
    CHECK(s.tau - b.tau < 4.0, "AUTO apenas se distingue entre suave y bruto (bloquea lo medido)",
          s.tau - b.tau, 1.0, 3.0);
    WARN(s.tau - b.tau < 5.0,
         "AUTO: la ley program-dependent casi no actua (deberia bajar de 30 a 3 ms)",
         s.tau - b.tau, 27.0); }

  // C) frentes LENTOS (el nivel sube en rampa cruzando el umbral)
  printf("\n  C) frente LENTO: nivel subiendo en rampa (cruza el umbral y sigue)\n");
  printf("     rampa    FAST tau   AUTO tau   FAST retardo   AUTO retardo   AUTO recup\n");
  for (double r : {5.0, 20.0, 60.0}) {
    Trace f = run(true, 20.0, 4.0, r), a = run(false, 20.0, 4.0, r);
    printf("    %5.0f ms  %8.2f  %9.2f  %12.2f  %13.2f  %10.1f\n",
           r, f.tau, a.tau, f.maxLag, a.maxLag, a.catchUp);
    CHECK(a.maxLag > f.maxLag, "frente lento: AUTO se queda mas retrasado que FAST",
          a.maxLag - f.maxLag, 2.5, 3.0);
    CHECK(a.catchUp < 200.0, "AUTO recupera el retardo en menos de 200 ms", a.catchUp, 90.0, 110.0);
  }

  // D) el RATIO cambia la profundidad, no la constante (en FAST)
  printf("\n  D) RATIO: cambia la GR final, no el tau (FAST)\n");
  for (double r : {2.0, 4.0, 10.0}) {
    Trace t = run(true, 20.0, r);
    printf("     RATIO %4.1f   GRfinal %6.2f dB   tau %5.2f ms   t90 %6.2f ms\n",
           r, t.finalGr, t.tau, t.t90);
    CHECK(fabs(t.tau - fa.tau) < 1.2, "tau independiente del RATIO", t.tau, fa.tau, 1.2);
  }

  // E) cotejo end-to-end por XxlDSP::process()
  printf("\n  E) end-to-end por el plugin (bloques de 16 muestras = 0.33 ms)\n");
  double g1 = 0, g2 = 0;
  double eFa = endToEndT90(true, &g1), eAu = endToEndT90(false, &g2);
  printf("     FAST: GRfinal %.2f dB   t90 %.2f ms   [Dyn aislado %.2f ms]\n", g1, eFa, fa.t90);
  printf("     AUTO: GRfinal %.2f dB   t90 %.2f ms   [Dyn aislado %.2f ms]\n", g2, eAu, au.t90);
  CHECK(fabs(eFa - fa.t90) < 3.0, "plugin y bloque aislado coinciden (FAST)", eFa, fa.t90, 3.0);
  CHECK(fabs(eAu - au.t90) < 4.0, "plugin y bloque aislado coinciden (AUTO)", eAu, au.t90, 4.0);
  CHECK(eFa < eAu, "en el plugin FAST tambien va por delante", eAu - eFa, 20.0, 15.0);

  Trace b30 = run(false, 30.0, 4.0), b6 = run(false, 6.0, 4.0);
  printf("\n  == contra la spec (ESPEC 7) ==\n");
  printf("     FAST: la spec dice 3 ms (constante del integrador). Medido: tau dominante\n");
  printf("           %.2f ms, 50%% en %.2f ms y 90%% en %.2f ms. El 3 ms NO es el tiempo que\n",
         fa.tau, fa.t50, fa.t90);
  printf("           tarda la GR: el detector RMS de 10 ms va delante y manda en la cola.\n");
  printf("     AUTO: la spec dice 3..30 ms program-dependent. Medido: %.2f ms (paso bruto) a\n",
         b30.tau);
  printf("           %.2f ms (paso suave), o sea SIEMPRE cerca del techo de 30 ms. La pendiente\n", b6.tau);
  printf("           que usa la ley se mide sobre la SALIDA del detector (ya suavizada), no\n");
  printf("           sobre el frente de onda, y decae a 0 en ~1 ms: la ley no llega a abrir.\n");
  printf("           90%% en %.2f ms.\n", au.t90);
  printf("     (%d aviso(s): desviaciones de spec informativas, no fallos)\n", warns);
  printf(fails ? "\nprobe_atk: HAY FALLOS\n" : "\nprobe_atk: TODO OK\n");
  return fails;
}
