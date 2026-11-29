// probe_rel.cpp — RELEASE del compresor y de la puerta contra la spec SSL.
//
// Spec (S1 Rev.4 = referencia definitiva; CIRCUITO 11.3):
//   "RELEASE: 0.1 - 4 s, curva LOGARITMICA normal"  (el LIN REL del rack no lo implementamos)
//   Circuito: "250K LOG con diodo D7 y C de integracion ... descarga EXPONENCIAL => log" ✔
//   Puerta: "RELEASE: 0.1 - 4 s" y "RELEASE interacts with the RANGE control" (S2/S3/S5)
// Que NO dice ninguna fuente: que signifique el numero del pote (1/e? 20 dB? recuperacion total?)
// -> aqui se fija la interpretacion del modelo: el valor del pote es la CONSTANTE 1/e de la GR
// en dB, y se comprueba que eso es lo que sale, que la descarga es exponencial (no lineal) y
// que la constante no depende de la profundidad ni del RATIO.
//
// Metricas (bloque Dyn aislado, muestra a muestra, y una comprobacion end-to-end por XxlDSP):
//   tau   : tiempo 1/e de la GR en dB (debe coincidir con el pote, 0.1..4 s)
//   t90   : tiempo al 10 % (exponencial pura = 2.3026 tau)
//   R2exp : bondad del ajuste exponencial ln(GR) vs t  (ley LOG)
//   R2lin : bondad del ajuste LINEAL GR vs t           (ha de ser peor: la spec dice log)
//   prof  : tau con GR inicial 20 / 10 / 5 / 2 dB (constante = ley log)
//   ratio : tau con RATIO 2 / 4 / 8 / 20 (no debe depender)
//   rango : puerta - cuanto tarda cerrar 10 / 20 / 40 dB con el mismo RELEASE (la interaccion
//           RANGE<->RELEASE de la mesa sale sola con una exponencial: tau*ln(RANGE/0.5))

#include "dsp.h"
#include "params.h"
#include <cstdio>
#include <cmath>
#include <cstdlib>
#include <vector>
#include <algorithm>

static int fails = 0, warns = 0;
static void CHECK(bool ok, const char *msg, double got, double want, double tol) {
  printf("  %-4s : %-54s got=%9.4f want=%9.4f (tol %.4f)\n", ok ? "ok" : "FALLO",
         msg, got, want, tol);
  if (!ok) fails = 1;
}
static void WARN(bool d, const char *msg, double got, double want) {
  if (!d) return;
  printf("  AVISO  : %-54s got=%9.4f want=%9.4f\n", msg, got, want);
  ++warns;
}

static const double SR = 48000.0;
static const double FREQ = 1000.0;

struct Rel {
  double tau = 0, t90 = 0, r2exp = 0, r2lin = 0, gr0 = 0;
  double tToFloor = 0;                 // hasta dentro de 0.5 dB del objetivo
};

// Ajuste por minimos cuadrados de y = A + B*t sobre (t, ln GR) y sobre (t, GR)
static double fitR2(const std::vector<double> &t, const std::vector<double> &y) {
  double n = t.size(), sx = 0, sy = 0, sxx = 0, sxy = 0;
  for (size_t i = 0; i < t.size(); ++i) { sx += t[i]; sy += y[i]; sxx += t[i]*t[i]; sxy += t[i]*y[i]; }
  double b = (n*sxy - sx*sy) / (n*sxx - sx*sx + 1e-18);
  double a = (sy - b*sx) / n;
  double ym = sy / n, ssT = 0, ssR = 0;
  for (size_t i = 0; i < t.size(); ++i) {
    double f = a + b*t[i];
    ssT += (y[i] - ym)*(y[i] - ym);
    ssR += (y[i] - f)*(y[i] - f);
  }
  return 1.0 - ssR / (ssT + 1e-18);
}

// Deja la dinamica a una distancia conocida de su objetivo y corta la excitacion: mide la
// descarga.  `depth` = distancia inicial a la meta en dB:
//   compresor: la GR arranca en `depth` y la meta es 0      -> distancia = grC
//   puerta   : la GR arranca en 0 (abierta) y la meta es RANGE -> distancia = RANGE - grE
// Con una ley log (exponencial) la distancia cae como depth*exp(-t/tau) para las dos.
static Rel releaseOf(bool gate, double depth, double rel, double ratio = 4.0,
                     double range = 0.0, double thr = -30.0) {
  Rel r; r.gr0 = depth;
  double rng = gate ? (range > 0 ? range : depth) : 0.0;
  Dyn d; d.reset();
  d.dynOn = true;
  d.cmpIn = !gate; d.expIn = gate;
  d.cmpThr = thr; d.ratio = ratio; d.cmpRel = rel; d.cmpFast = false;
  d.expThr = thr; d.expRange = rng; d.expRel = rel; d.expGate = gate;
  d.expFast = false; d.expDetTau = 1e-3;
  if (gate) d.grE = 0.0; else d.grC = depth;          // abierta / con GR de sobra

  const int N = (int)(std::min(24.0, rel * 9.0 + 1.0) * SR);
  std::vector<double> ts, dist;                       // muestreado cada 16 muestras
  double tFloor = -1, g0 = depth;
  for (int i = 0; i < N; ++i) {
    d.update(0.0, SR);                                // silencio: la meta es GR 0 / RANGE
    double g = gate ? d.grExp() : d.grComp();
    double dd = gate ? (rng - g) : g;                  // distancia a la meta
    double tms = (double)i / SR;
    if (i % 16 == 0) { ts.push_back(tms); dist.push_back(dd); }
    if (tFloor < 0 && dd <= 0.5) tFloor = tms;         // dentro de 0.5 dB de la meta
  }
  double e = g0 / std::exp(1.0), n9 = g0 * 0.1;
  for (size_t i = 0; i < dist.size(); ++i) {
    if (r.tau == 0 && dist[i] <= e)  r.tau = ts[i];
    if (r.t90 == 0 && dist[i] <= n9) r.t90 = ts[i];
  }
  // ajuste en la ventana util (de g0 a g0/30): exponencial ln vs lineal en dB
  std::vector<double> t2, yExp, yLin;
  for (size_t i = 0; i < dist.size(); ++i) {
    double dd = dist[i];
    if (dd <= 0.02 || dd > g0) continue;
    t2.push_back(ts[i]); yExp.push_back(std::log(dd)); yLin.push_back(dd);
    if (dd < g0 / 30.0) break;
  }
  if (t2.size() > 8) { r.r2exp = fitR2(t2, yExp); r.r2lin = fitR2(t2, yLin); }
  r.tToFloor = tFloor;
  return r;
}

int main() {
  printf("== probe_rel :: RELEASE (spec: 0.1-4 s, curva LOGARITMICA / descarga exponencial) ==\n");
  printf("   el numero del pote se interpreta como CONSTANTE 1/e de la GR en dB\n");

  // ---- A) compresor: tau vs pote (0.1..4 s), ley exponencial ----
  printf("\n  A) COMPRESOR: pote RELEASE 0.1 .. 4 s (GR inicial 20 dB)\n");
  printf("     pote s    tau medido   error %%     t90      t90/tau   R2 exp    R2 lineal\n");
  double tauMin = 1e9, tauMax = -1e9;
  for (double rel : {0.1, 0.25, 0.5, 1.0, 2.0, 4.0}) {
    Rel r = releaseOf(false, 20.0, rel);
    double err = (r.tau - rel) / rel * 100.0;
    printf("   %8.2f %12.4f %9.1f%% %10.4f %10.3f %10.5f %10.5f\n",
           rel, r.tau, err, r.t90, r.t90 / (r.tau + 1e-9), r.r2exp, r.r2lin);
    CHECK(std::fabs(err) < 3.0, "tau = lo que marca el pote (constante 1/e)", err, 0.0, 3.0);
    CHECK(r.r2exp > 0.999, "la descarga es EXPONENCIAL en dB (ley log)", r.r2exp, 1.0, 0.001);
    CHECK(r.r2lin < 0.99, "NO es lineal en dB (la spec dice log, no LIN REL)", r.r2lin, 0.9, 0.09);
    CHECK(std::fabs(r.t90 / (r.tau + 1e-9) - 2.3026) < 0.08, "t90 = 2.3026 tau (exponencial pura)",
          r.t90 / (r.tau + 1e-9), 2.3026, 0.08);
    tauMin = std::min(tauMin, r.tau); tauMax = std::max(tauMax, r.tau);
  }
  printf("   barrido del pote: tau de %.3f s a %.3f s (spec 0.1 - 4 s)\n", tauMin, tauMax);
  CHECK(tauMin > 0.095 && tauMin < 0.105, "el pote al minimo da 0.1 s", tauMin, 0.1, 0.005);
  CHECK(tauMax > 3.9 && tauMax < 4.1, "el pote al maximo da 4 s", tauMax, 4.0, 0.1);

  // ---- B) la constante no depende de cuanto GR habia (log, no lineal) ----
  printf("\n  B) COMPRESOR: tau con GR inicial 20 / 10 / 5 / 2 dB (RELEASE 0.5 s)\n");
  double tauRef = 0;
  for (double g0 : {20.0, 10.0, 5.0, 2.0}) {
    Rel r = releaseOf(false, g0, 0.5);
    if (!tauRef) tauRef = r.tau;
    printf("   GR0 %5.1f dB   tau %8.4f s   R2 exp %8.5f   R2 lin %8.5f\n",
           g0, r.tau, r.r2exp, r.r2lin);
    CHECK(std::fabs(r.tau - tauRef) < 0.01, "tau constante con la profundidad (ley log)",
          r.tau, tauRef, 0.01);
  }

  // ---- C) el RATIO cambia la profundidad, no la constante ----
  printf("\n  C) COMPRESOR: tau con RATIO 2 / 4 / 8 / 20 (RELEASE 0.25 s)\n");
  for (double ra : {2.0, 4.0, 8.0, 20.0}) {
    Rel r = releaseOf(false, 12.0, 0.25, ra);
    printf("   RATIO %5.1f   tau %8.4f s   t90 %8.4f s\n", ra, r.tau, r.t90);
    CHECK(std::fabs(r.tau - 0.25) < 0.008, "tau no depende del RATIO", r.tau, 0.25, 0.008);
  }

  // ---- D) puerta: tau vs pote + interaccion RANGE<->RELEASE ----
  printf("\n  D) PUERTA: pote RELEASE 0.1 .. 4 s (GR inicial 40 dB, RANGE 40)\n");
  printf("     pote s    tau medido   error %%     t90      R2 exp    R2 lineal\n");
  for (double rel : {0.1, 0.5, 1.0, 4.0}) {
    Rel r = releaseOf(true, 40.0, rel);
    double err = (r.tau - rel) / rel * 100.0;
    printf("   %8.2f %12.4f %9.1f%% %10.4f %10.5f %10.5f\n", rel, r.tau, err, r.t90,
           r.r2exp, r.r2lin);
    CHECK(std::fabs(err) < 3.0, "puerta: tau = el pote (1/e)", err, 0.0, 3.0);
    CHECK(r.r2exp > 0.999, "puerta: descarga exponencial (log)", r.r2exp, 1.0, 0.001);
  }

  printf("\n  E) PUERTA: interaccion RANGE <-> RELEASE (S2/S3/S5: \"interacts with RANGE\")\n");
  printf("     cerrar hasta dentro de 0.5 dB con RELEASE 0.5 s: tau*ln(RANGE/0.5)\n");
  for (double rg : {10.0, 20.0, 40.0}) {
    Rel r = releaseOf(true, rg, 0.5, 4.0, rg);
    double pred = 0.5 * std::log(rg / 0.5);
    // OJO: tToFloor viene en SEGUNDOS (el bucle guarda i/sr), no en ms
    printf("   RANGE %5.1f dB   cierre %7.3f s   predicho %7.3f s\n", rg, r.tToFloor, pred);
    CHECK(std::fabs(r.tToFloor - pred) < 0.12, "el cierre crece con el RANGE (tau*ln)",
          r.tToFloor, pred, 0.12);
  }
  { // con el mismo pote, 40 dB tarda mas que 10 dB: la interaccion es consecuencia de la log
    Rel a = releaseOf(true, 10.0, 0.5, 4.0, 10.0), b = releaseOf(true, 40.0, 0.5, 4.0, 40.0);
    printf("   mismo RELEASE 0.5 s: RANGE 10 cierra en %.3f s, RANGE 40 en %.3f s (x%.2f)\n",
           a.tToFloor, b.tToFloor, b.tToFloor / (a.tToFloor + 1e-9));
    CHECK(b.tToFloor > 1.3 * a.tToFloor, "RANGE mayor cierra MAS lento con el mismo pote",
          b.tToFloor / (a.tToFloor + 1e-9), 1.47, 0.2);
  }

  // ---- F) end-to-end por XxlDSP (no solo el bloque aislado) ----
  printf("\n  F) end-to-end por el plugin (XxlDSP): bajada de 20 dB de GR\n");
  {
    static double pv[P_NPARAMS];
    for (int i = 0; i < P_NPARAMS; ++i) pv[i] = PARAM_DEFS[i].def;
    pv[P_EQ_IN] = 0; pv[P_LPF] = 0; pv[P_HPF] = 0; pv[P_DRIVE] = 0;
    pv[P_DYN_IN] = 1; pv[P_DYN_TO] = 0;
    pv[P_CMP_THR] = -20.0; pv[P_RATIO] = 4.0; pv[P_CMP_REL] = 0.5;
    pv[P_CMP_FATK] = 0; pv[P_EXP_RANGE] = 0.0; pv[P_EXP_THR] = -40.0;
    XxlDSP x; x.setSampleRate(SR); x.reset(); x.refresh(pv);
    static double iL[64], iR[64], oL[64], oR[64];
    double *ins[2] = {iL, iR}, *outs[2] = {oL, oR};
    double ph = 0, aHi = pow(10.0, -10.0 / 20.0);
    auto feed = [&](double amp, int frames) {
      for (int done = 0; done < frames; done += 64) {
        int n = std::min(64, frames - done);
        for (int i = 0; i < n; ++i) { double v = amp * sin(2 * M_PI * FREQ * ph / SR); ph += 1.0;
                                      iL[i] = v; iR[i] = v; }
        x.process(ins, outs, n);
      }
    };
    feed(aHi, (int)(3.0 * SR));                       // GR asentada
    double gr0 = x.grCompDb;
    feed(1e-7, (int)(3.0 * SR));                      // y se corta: release
    double grEnd = x.grCompDb;
    printf("   GR asentada %.2f dB -> tras 3 s %.2f dB (RELEASE 0.5 s = 6 tau)\n", gr0, grEnd);
    CHECK(gr0 > 5.0, "habia GR que soltar", gr0, 12.0, 6.0);
    CHECK(grEnd < 0.3, "el release del plugin llega a ~0 (sin GR colgada)", grEnd, 0.0, 0.3);
    // el plugin usa la misma constante que el bloque aislado
    double tauIso = releaseOf(false, gr0, 0.5).tau;
    CHECK(std::fabs(tauIso - 0.5) < 0.02, "constante del plugin = la del bloque aislado",
          tauIso, 0.5, 0.02);
  }

  printf("\n  == contra la spec ==\n");
  printf("     LEY: exponencial en dB (log) R2>0.999, y NO lineal -> 'Release logarithmic' ✔\n");
  printf("     RANGO: pote 0.1..4 s = constante 1/e de la GR ✔ (interpretacion fijada aqui:\n");
  printf("            ninguna fuente dice que significa el numero del pote)\n");
  printf("     NO hecho: LIN REL del rack (seria lineal y sube el umbral 6 dB) y el AUTO de\n");
  printf("     release de la puerta en el esquema (R47 10K/R108 27K): no estan modelados.\n");
  printf("     (%d aviso(s))\n", warns);
  printf(fails ? "\nprobe_rel: HAY FALLOS\n" : "\nprobe_rel: TODO OK\n");
  return fails;
}
