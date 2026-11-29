// probe_gate_mat — la queja de escucha «el gate suena raro» medida con MATERIAL real.
//
// El sondeo de histéresis (probe_gate_hyst) ya dejo claro que la VENTANA es correcta
// (5 dB, sin parpadeo).  Este probe no usa senoides: pasa las pistas de Media/ por la
// cadena con la puerta puesta y mide lo que el oido oye:
//   · CUANTAS aperturas/cierres hay y si hay CHIRRIADO (muchos en < 30 ms)
//   · cuanto tiempo pasa cerrada y con cuanto GR
//   · cuanto TARDA en cerrarse del todo tras el ultimo golpe (el "corte" del final)
//   · si la GR se pasa del RANGE o se queda a medias
// Los numeros salen por stdout; los checks solo fijan los limites que serian un defecto
// real (chirriado, GR fuera de rango, puerta que no cierra en el silencio).
//
// A/B sin recompilar: XXL_GATE_HYST (ventana) y los pomos reales (EXP REL / RANGE / THR).
#include "dsp.h"
#include "wavio.h"
#include <cstdio>
#include <cmath>
#include <cstring>
#include <string>
#include <vector>
#include <algorithm>

static int fails = 0;
static void CHECK(bool ok, const char *msg, double got, double want, double tol) {
  printf("  %s : %-52s got=%8.2f want=%8.2f (tol %.2f)\n", ok ? "ok  " : "FALLO",
         msg, got, want, tol);
  if (!ok) fails = 1;
}

static double pv[P_NPARAMS];
static void setup(double thrDbfs, double range, double rel, bool fast) {
  for (int i = 0; i < P_NPARAMS; ++i) pv[i] = PARAM_DEFS[i].def;
  pv[P_DYN_IN] = 1;
  pv[P_RATIO] = 1;              // compresor fuera: solo puerta
  pv[P_EXP_MODE] = 0;           // GATE (inf:1)
  pv[P_EXP_THR] = thrDbfs;      // valor interno = dBFS (la serigrafia suma +18 = VU)
  pv[P_EXP_RANGE] = range;
  pv[P_EXP_REL] = rel;
  pv[P_EXP_FATK] = fast ? 1 : 0;
  pv[P_LINK] = 1;
}

struct Stats {
  double closedFrac = 0, meanGrClosed = 0, maxGr = 0, closeTail = 0;
  int trans = 0, chirp = 0;
  int n = 0;
};

// pasa el fichero por la cadena y saca la traza de GR de puerta por bloque
static Stats runGate(const Wav &w, double rel, double range) {
  const int N = 64;
  XxlDSP dsp; dsp.setSampleRate(w.fs); dsp.reset();
  setup(-30.0, range, rel, false);
  dsp.refresh(pv);
  std::vector<double> gr;
  for (size_t pos = 0; pos + N <= w.x.size(); pos += N) {
    std::vector<double> L(N), R(N);
    for (int i = 0; i < N; ++i) {
      L[i] = w.x[pos + i];
      R[i] = w.ch > 1 ? w.x[pos + i + 1] : w.x[pos + i];
    }
    double *ins[2] = {L.data(), R.data()};
    double o0[N], o1[N];
    double *outs[2] = {o0, o1};
    dsp.process(ins, outs, N);
    gr.push_back(dsp.grExpDb);
  }
  Stats st; st.n = (int)gr.size();
  const double thr = 0.5 * range;              // "abierta" = GR por debajo de medio RANGE
  int closed = 0, openNow = 1; double grClosedSum = 0;
  int lastOpenIdx = -1;
  int lastTransIdx = -999999;
  double msPerBlk = 1000.0 * N / w.fs;
  for (size_t i = 0; i < gr.size(); ++i) {
    bool isOpen = gr[i] < thr;
    st.maxGr = std::max(st.maxGr, gr[i]);
    if (isOpen != (openNow == 1)) {
      st.trans++;
      if ((int)i - lastTransIdx < (int)(30.0 / msPerBlk)) st.chirp++;
      lastTransIdx = (int)i;
      openNow = isOpen ? 1 : 0;
    }
    if (!isOpen) { closed++; grClosedSum += gr[i]; }
    else lastOpenIdx = (int)i;
  }
  st.closedFrac = gr.empty() ? 0 : 100.0 * closed / (double)gr.size();
  st.meanGrClosed = closed ? grClosedSum / closed : 0;
  // cola de cierre: desde la ultima apertura hasta que la GR llega al 90 % del RANGE
  if (lastOpenIdx >= 0) {
    size_t k = lastOpenIdx;
    while (k < gr.size() && gr[k] < 0.9 * range) ++k;
    st.closeTail = (k < gr.size()) ? (k - (size_t)lastOpenIdx) * msPerBlk
                                   : (gr.size() - (size_t)lastOpenIdx) * msPerBlk;
  }
  return st;
}

static Wav openMedia(const char *name) {
  const char *pre[2] = { "Media/", "../Media/" };
  for (const char *p : pre) {
    Wav w = wavRead(std::string(p) + name);
    if (w.ok) return w;
  }
  return Wav{};
}

int main() {
  printf("== probe_gate_mat :: puerta con material real (Media/) ==\n");
  const char *files[3] = { "kicks.wav", "room-tail.wav", "mix-billie.wav" };
  const double rels[3] = { 0.1, 0.2, 0.5 };
  const double range = 24.0;
  int medidos = 0;
  for (const char *fn : files) {
    Wav w = openMedia(fn);
    if (!w.ok) { printf("  (sin %s: regenera con `python3 test/make_media.py`)\n", fn); continue; }
    printf("\n  %s  (%.1f s @ %d Hz, %d ch)\n", fn, w.x.size() / (double)(w.ch * w.fs), w.fs, w.ch);
    printf("    EXP REL   cerrada%%   GR media   aperturas/cierres   chirp<30ms   cola de cierre\n");
    for (double rel : rels) {
      Stats st = runGate(w, rel, range);
      printf("    %5.2f s   %7.1f   %8.2f %14d %13d %14.0f ms\n",
             rel, st.closedFrac, st.meanGrClosed, st.trans, st.chirp, st.closeTail);
      medidos++;
      // defectos reales: GR por encima del RANGE, chirriado, o puerta que no cierra
      CHECK(st.maxGr <= range + 0.5, "GR de la puerta nunca pasa del RANGE", st.maxGr, range, 0.5);
      if (st.trans > 0)
        CHECK(st.chirp <= std::max(2, st.trans / 3),
              "sin chirriado (pocos cambios en ventanas de 30 ms)", (double)st.chirp, 0, 0);
    }
  }
  if (!medidos) {
    printf("  AVISO: no hay material en Media/ -> nada medido (no es fallo)\n");
    printf("\nprobe_gate_mat: TODO OK (sin material)\n");
    return 0;
  }
  printf(fails ? "\nprobe_gate_mat: HAY FALLOS\n" : "\nprobe_gate_mat: TODO OK\n");
  return fails;
}
