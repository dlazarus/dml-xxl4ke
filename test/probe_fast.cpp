// probe_fast.cpp — el BOTON FAST de verdad, medido de punta a punta.
//
// Queja del usuario (29-nov): con XXL_CMP_DET_FAST=1 el FAST "se oye casi igual que el NORMAL".
// Este probe NO usa el DSP interno: carga el .clap de verdad (dlopen, el mismo camino que
// REAPER), mete los params por EVENTS de CLAP (como hace el host: clap.params no trae
// set_value), y mide la SALIDA, no el GR interno.  Asi queda verificado el hilo completo:
//   boton F.ATK -> param 9 -> plugin.cpp -> XxlDSP -> Dyn -> XXL_CMP_DET_FAST
//
// Se miden cuatro combinaciones (FAST on/off x balistica del detector 10 ms / 1 ms):
//   t_clamp : ms desde el escalon hasta que la salida entra en el regimen comprimido
//             (+1 dB sobre el nivel final) -> "lo tarde que llega el aplastamiento"
//   squash  : reduccion de PICO en dB con kicks.wav -> "cuanto le come el transitorio"
// La LEY en regimen permanente tiene que dar el MISMO nivel de salida en las cuatro (el
// botador solo mueve la balistica transitoria); si eso cambia, el botador esta tocando otra cosa.

#include <dlfcn.h>
#include <cstdio>
#include <cstring>
#include <cmath>
#include <cstdlib>
#include <vector>
#include <string>
#include <algorithm>

#include "../src/params.h"
#include "wavio.h"

#include <clap/entry.h>
#include <clap/host.h>
#include <clap/events.h>
#include <clap/audio-buffer.h>
#include <clap/process.h>
#include <clap/factory/plugin-factory.h>
#include <clap/ext/params.h>

static int fails = 0, warns = 0;
static void CHECK(bool ok, const char *msg, double got, double want, double tol) {
  printf("  %-4s : %-54s got=%9.3f want=%9.3f (tol %.3f)\n", ok ? "ok" : "FALLO",
         msg, got, want, tol);
  if (!ok) fails = 1;
}
static void WARN(bool d, const char *msg, double got, double want) {
  if (!d) return;
  printf("  AVISO  : %-54s got=%9.3f want=%9.3f\n", msg, got, want);
  ++warns;
}

static uint32_t zero_size(const clap_input_events_t *) { return 0; }
static const clap_event_header_t *zero_get(const clap_input_events_t *, uint32_t) { return nullptr; }
static const clap_input_events_t EMPTYQ = {nullptr, zero_size, zero_get};
static bool out_push(const clap_output_events_t *, const clap_event_header_t *) { return true; }
static const clap_output_events_t OUTQ = {nullptr, out_push};
static const void *host_getExt(const clap_host_t *, const char *) { return nullptr; }
static void host_noop(const clap_host_t *) {}
static const clap_host_t HOST = {
    CLAP_VERSION, nullptr, "probe_fast", "Apolo", "", "0.1",
    host_getExt, host_noop, host_noop, host_noop,
};

// ---- cola de eventos de entrada (asi se mueven los params: clap.params no tiene set_value)
struct Evq {
  std::vector<std::vector<uint8_t>> slots;
  uint32_t n = 0;
  void clear() { slots.clear(); n = 0; }
  void param(clap_id id, double v, int32_t st = 0) {
    slots.push_back(std::vector<uint8_t>(sizeof(clap_event_param_value_t)));
    auto *e = (clap_event_param_value_t *)slots.back().data();
    e->header.type = CLAP_EVENT_PARAM_VALUE;
    e->header.size = (uint32_t)sizeof(clap_event_param_value_t);
    e->header.time = st;
    e->header.flags = 0;
    e->param_id = id;
    e->cookie = nullptr;
    e->value = v;
    ++n;
  }
  static uint32_t sz(const clap_input_events_t *q) { return ((Evq *)q->ctx)->n; }
  static const clap_event_header_t *get(const clap_input_events_t *q, uint32_t i) {
    Evq *s = (Evq *)q->ctx;
    uint32_t k = 0;
    for (auto &b : s->slots) { if (k == i) return (const clap_event_header_t *)b.data(); ++k; }
    return nullptr;
  }
  clap_input_events_t asInput() { clap_input_events_t q; q.ctx = this; q.size = sz; q.get = get; return q; }
};

static const char *PATH = nullptr;
static const clap_plugin_params_t *PRM = nullptr;

// instancia nueva con los params pedidos (parametros fisicos, como los ve REAPER)
static const clap_plugin_t *mkInstance(double fast, double &sr, uint32_t &blk) {
  static void *lib = nullptr;
  static const clap_plugin_entry_t *entry = nullptr;
  if (!lib) {
    lib = dlopen(PATH, RTLD_NOW);
    if (!lib) { printf("dlopen %s: %s\n", PATH, dlerror()); return nullptr; }
    entry = (const clap_plugin_entry_t *)dlsym(lib, "clap_entry");
    if (!entry || !entry->init(PATH)) { printf("entry.init fallo\n"); return nullptr; }
  }
  auto f = (const clap_plugin_factory_t *)entry->get_factory(CLAP_PLUGIN_FACTORY_ID);
  const clap_plugin_t *p = f->create_plugin(f, &HOST, "com.dml.xxl4ke");
  if (!p || !p->init(p)) { printf("create/init fallo\n"); return nullptr; }
  PRM = (const clap_plugin_params_t *)p->get_extension(p, CLAP_EXT_PARAMS);
  blk = 64;
  if (!p->activate(p, sr, blk, blk)) { printf("activate fallo\n"); return nullptr; }
  p->start_processing(p);
  struct { clap_id id; double v; } set[] = {
    { P_EQ_IN, 0 }, { P_LPF, 0 }, { P_HPF, 0 }, { P_DRIVE, 0 },
    { P_DYN_IN, 1 }, { P_DYN_TO, 0 },                 // sidechain = entrada
    { P_CMP_THR, -20.0 }, { P_RATIO, 8.0 }, { P_CMP_REL, 0.5 },
    { P_EXP_RANGE, 0.0 }, { P_EXP_THR, -40.0 },       // puerta fuera
    { P_CMP_FATK, fast }, { P_LINK, 1 }, { P_TRIM, 0 }, { P_OUT_FADER, 0 },
  };
  Evq q;
  for (auto &s : set) q.param(s.id, s.v);
  clap_input_events_t in = q.asInput();
  static float iL[64], iR[64], oL[64], oR[64];
  float *ip[2] = {iL, iR}; float *op[2] = {oL, oR};
  for (int i = 0; i < (int)blk; ++i) { iL[i] = 1e-7f; iR[i] = 1e-7f; }
  clap_audio_buffer_t ib = {ip, nullptr, 2, 0, 0}, ob = {op, nullptr, 2, 0, 0};
  clap_process_t pr{}; pr.frames_count = blk; pr.audio_inputs = &ib; pr.audio_outputs = &ob;
  pr.audio_inputs_count = 1; pr.audio_outputs_count = 1; pr.in_events = &in; pr.out_events = &OUTQ;
  p->process(p, &pr);                                       // los params se aplican aqui
  // LECTURA DE VUELTA por la extension clap.params: asi se ve que el boton F.ATK (mismo param
  // que mueve la GUI en REAPER) ha entrado de verdad, no que se ha quedado en el evento.
  double got = -1;
  if (PRM && PRM->get_value(p, P_CMP_FATK, &got) && fabs(got - (fast ? 1.0 : 0.0)) > 1e-6) {
    printf("  AVISO  : P_CMP_FATK leido de vuelta = %.3f (se pedia %.1f)\n", got, fast ? 1.0 : 0.0);
  }
  return p;
}

// ---------- A) escalon senoidal por el .clap: t_clamp de la SALIDA ----------
struct Res { double tClamp = -1, lvlEnd = 0, lvl0 = 0; };

static Res stepRun(bool fast, double srD) {
  double sr = srD; uint32_t blk;
  const clap_plugin_t *p = mkInstance(fast ? 1.0 : 0.0, sr, blk);
  if (!p) return Res{};
  const double FREQ = 1000.0;
  const int PRE = (int)(0.20 * sr), POST = (int)(0.20 * sr);
  double aLo = pow(10.0, -45.0 / 20.0), aHi = pow(10.0, 0.0);
  static float iL[512], iR[512], oL[512], oR[512];
  float *ip[2] = {iL, iR}; float *op[2] = {oL, oR};
  clap_audio_buffer_t ib = {ip, nullptr, 2, 0, 0}, ob = {op, nullptr, 2, 0, 0};
  auto feed = [&](double amp, int frames) {
    static double ph = 0;
    for (int done = 0; done < frames; done += (int)blk) {
      int n = std::min<int>(blk, frames - done);
      clap_process_t pr{}; pr.frames_count = n; pr.audio_inputs = &ib; pr.audio_outputs = &ob;
      pr.audio_inputs_count = 1; pr.audio_outputs_count = 1;
      pr.in_events = &EMPTYQ; pr.out_events = &OUTQ;
      for (int i = 0; i < n; ++i) { double v = amp * sin(2 * M_PI * FREQ * ph / sr); ph += 1.0;
                                    iL[i] = (float)v; iR[i] = (float)v; }
      p->process(p, &pr);
    }
  };
  // version simple y clara: fase global, alimentamos y guardamos la salida en bloques
  static double ph = 0;
  auto feed2 = [&](double amp, int frames, std::vector<double> *outPk) {
    for (int done = 0; done < frames; done += (int)blk) {
      int n = std::min<int>(blk, frames - done);
      clap_process_t pr{}; pr.frames_count = n; pr.audio_inputs = &ib; pr.audio_outputs = &ob;
      pr.audio_inputs_count = 1; pr.audio_outputs_count = 1;
      pr.in_events = &EMPTYQ; pr.out_events = &OUTQ;
      for (int i = 0; i < n; ++i) { double v = amp * sin(2 * M_PI * FREQ * ph / sr); ph += 1.0;
                                    iL[i] = (float)v; iR[i] = (float)v; }
      p->process(p, &pr);
      if (outPk) { double m = 0; for (int i = 0; i < n; ++i)
                     m = std::max(m, std::max(fabs(oL[i]), fabs(oR[i])));
                   outPk->push_back(m); }
    }
  };
  feed2(aLo, PRE, nullptr);
  std::vector<double> pk;
  feed2(aHi, POST, &pk);
  Res r;
  // regimen: ultimo 30 % de la ventana, en RMS (el pico de bloque onduleia con el rizado
  // del detector de 1 ms y hacia comparaciones inestables entre modos)
  int k0 = (int)(pk.size() * 0.7);
  double acc = 0; int cnt = 0;
  for (size_t i = k0; i < pk.size(); ++i) { acc += pk[i] * pk[i]; ++cnt; }
  double rmsEnd = sqrt(acc / (cnt ? cnt : 1));
  double end = 0; for (size_t i = k0; i < pk.size(); ++i) end = std::max(end, pk[i]);
  r.lvlEnd = 20.0 * log10(rmsEnd + 1e-12);
  r.lvl0 = 20.0 * log10(pk[0] + 1e-12);
  // "en regimen" = la envolvente de salida ha bajado a dentro de +1 dB del nivel final
  // (arranca SIN comprimir y CAE hacia el regimen: el liston va hacia arriba, no abajo)
  double want = end * pow(10.0, 1.0 / 20.0);
  for (size_t i = 0; i < pk.size(); ++i) {
    if (pk[i] <= want) { r.tClamp = (double)i * blk / sr * 1000.0; break; }
  }
  p->deactivate(p); p->destroy(p);
  return r;
}

// ---------- B) kicks.wav por el .clap: reduccion de PICO ----------
struct Squash { double inPk = 0, outPk = 0, red = 0, rmsOut = 0; };

static Squash kickRun(bool fast, const Wav &w, double srD) {
  double sr = srD; uint32_t blk;
  const clap_plugin_t *p = mkInstance(fast ? 1.0 : 0.0, sr, blk);
  Squash s;
  if (!p) return s;
  static float iL[512], iR[512];
  float *ip[2] = {iL, iR}; static float oL[512], oR[512]; float *op[2] = {oL, oR};
  clap_audio_buffer_t ib = {ip, nullptr, 2, 0, 0}, ob = {op, nullptr, 2, 0, 0};
  int total = (int)w.x.size() / (w.ch ? w.ch : 1);
  double sum = 0; long cnt = 0;
  for (int done = 0; done < total; done += (int)blk) {
    int n = std::min<int>(blk, total - done);
    for (int i = 0; i < n; ++i) {
      double l = w.x[(size_t)(done + i) * w.ch], r = w.ch > 1 ? w.x[(size_t)(done + i) * w.ch + 1] : l;
      iL[i] = (float)l; iR[i] = (float)r;
      s.inPk = std::max(s.inPk, std::max(fabs(l), fabs(r)));
    }
    clap_process_t pr{}; pr.frames_count = n; pr.audio_inputs = &ib; pr.audio_outputs = &ob;
    pr.audio_inputs_count = 1; pr.audio_outputs_count = 1;
    pr.in_events = &EMPTYQ; pr.out_events = &OUTQ;
    p->process(p, &pr);
    for (int i = 0; i < n; ++i) {
      s.outPk = std::max(s.outPk, std::max(fabs(oL[i]), fabs(oR[i])));
      sum += oL[i] * oL[i] + oR[i] * oR[i]; cnt += 2;
    }
  }
  s.red = 20.0 * log10((s.outPk + 1e-12) / (s.inPk + 1e-12));
  s.rmsOut = 10.0 * log10(sum / (double)cnt + 1e-12);
  p->deactivate(p); p->destroy(p);
  return s;
}

int main(int argc, char **argv) {
  PATH = argc > 1 ? argv[1] : "build/dmlxxl4ke.clap";
  printf("== probe_fast :: el boton FAST por el .clap real (dlopen + events de CLAP) ==\n");
  printf("   umbral -20 dBFS, RATIO 8, RELEASE 0.5 s, puerta fuera, bloques de 64\n");

  // A) escalon: balistica con el boton FAST
  printf("\n  A) escalon -45 -> 0 dBFS por el plugin: t_clamp (salida en regimen, +1 dB)\n");
  printf("     modo                     nivel final   salida inicial   t_clamp ms\n");
  struct Row { const char *name; bool fast; const char *det; };
  Row rows[] = {
    { "NORMAL, sin env (defecto)", false, nullptr },
    { "NORMAL, det_fast=0",       false, "0" },
    { "FAST,    det_fast=0 (10 ms)", true, "0" },
    { "FAST,    det_fast=4 ms",   true,  "4" },
    { "FAST,    det_fast=1 ms",   true,  "1" },
    { "FAST,    sin env = DEFECTO", true, nullptr },
  };
  double tNorm10 = 0, tNormK = 0, tFast10 = 0, tFast1 = 0, tFastDef = 0, lvlEndRef = 0;
  for (auto &r : rows) {
    if (r.det) setenv("XXL_CMP_DET_FAST", r.det, 1); else unsetenv("XXL_CMP_DET_FAST");
    Res x = stepRun(r.fast, 48000.0);
    printf("   %-24s %10.2f %15.2f %11.2f\n", r.name, x.lvlEnd, x.lvl0, x.tClamp);
    CHECK(x.tClamp > 0, "la salida entra en regimen (hay medida)", x.tClamp, 5.0, 5.0);
    if (!lvlEndRef) lvlEndRef = x.lvlEnd;
    CHECK(fabs(x.lvlEnd - lvlEndRef) < 0.4, "EL NIVEL FINAL no cambia con el botador (misma ley)",
          x.lvlEnd, lvlEndRef, 0.4);
    if (!r.fast && !r.det) tNorm10 = x.tClamp;
    if (!r.fast && r.det) tNormK = x.tClamp;
    if (r.fast && r.det && !strcmp(r.det, "0")) tFast10 = x.tClamp;
    if (r.fast && r.det && !strcmp(r.det, "1")) tFast1 = x.tClamp;
    if (r.fast && !r.det) tFastDef = x.tClamp;
  }
  unsetenv("XXL_CMP_DET_FAST");
  printf("   NORMAL %.2f | FAST con balistica larga (env=0) %.2f | FAST defecto %.2f | FAST env=1 %.2f\n",
         tNorm10, tFast10, tFastDef, tFast1);
  CHECK(fabs(tFastDef - tFast1) < 0.8, "el DEFECTO del binario equivale a det_fast=1 ms",
        tFastDef, tFast1, 0.8);
  CHECK(fabs(tNormK - tNorm10) < 0.6, "XXL_CMP_DET_FAST no afecta al NORMAL (solo al boton FAST)",
        tNormK, tNorm10, 0.6);
  CHECK(tFast10 > 7.0, "con det_fast=0 (balistica larga) el FAST sigue lento (~16 ms)",
        tFast10, 16.0, 4.0);
  CHECK(tFast1 < 4.0, "FAST con 1 ms de media llega en < 4 ms (los 3 ms de la spec)", tFast1, 2.7, 1.5);
  CHECK(tFastDef < 4.0, "FAST de DEFECTO (sin env) llega en < 4 ms", tFastDef, 2.7, 1.5);
  CHECK(tFast10 / (tFast1 + 1e-9) > 2.5, "el botador ACELERA el FAST de verdad (>=2.5x)",
        tFast10 / (tFast1 + 1e-9), 4.0, 1.5);
  CHECK(tNorm10 / (tFast1 + 1e-9) > 2.5, "FAST(1 ms) vs NORMAL: diferencia clara (>2.5x)",
        tNorm10 / (tFast1 + 1e-9), 4.0, 1.5);
  CHECK(tNorm10 / (tFastDef + 1e-9) > 2.5, "FAST de defecto vs NORMAL: diferencia audible (>2.5x)",
        tNorm10 / (tFastDef + 1e-9), 6.0, 2.0);

  // B) material real: cuanto se come el transitorio
  printf("\n  B) kicks.wav por el plugin: reduccion de PICO (cuanto aplasta el golpe)\n");
  Wav w = wavRead("Media/kicks.wav");
  if (!w.ok) w = wavRead("../Media/kicks.wav");
  if (!w.ok) {
    printf("   (sin Media/kicks.wav: se omite la medida con material)\n");
    WARN(true, "material no disponible", 0, 0);
  } else {
    printf("     modo                     pico in    pico out   reduccion dB   RMS out\n");
    double norm = 0, f10 = 0, f1 = 0;
    const char *dets[] = { "0", "1", nullptr };
    double fDef = 0;
    for (int k = 0; k < 3; ++k) {
      for (int fast = 0; fast < 2; ++fast) {
        if (dets[k]) setenv("XXL_CMP_DET_FAST", dets[k], 1); else unsetenv("XXL_CMP_DET_FAST");
        Squash s = kickRun(fast, w, (double)w.fs);
        const char *nm = fast ? (dets[k] ? (dets[k][0]=='0' ? "FAST, det_fast=0 (10 ms)" : "FAST, det_fast=1 ms")
                                        : "FAST, sin env = DEFECTO")
                              : (dets[k] ? (dets[k][0]=='0' ? "NORMAL, det_fast=0" : "NORMAL, det_fast=1")
                                         : "NORMAL, sin env (defecto)");
        if (fast && !dets[k]) fDef = s.red;
        printf("   %-26s %8.2f %10.2f %12.2f %10.2f\n", nm, 20 * log10(s.inPk), 20 * log10(s.outPk),
               s.red, s.rmsOut);
        if (!fast && !dets[k]) norm = s.red;
        if (fast && dets[k] && dets[k][0] == '0') f10 = s.red;
        if (fast && dets[k] && dets[k][0] == '1') f1 = s.red;
      }
    }
    unsetenv("XXL_CMP_DET_FAST");
    printf("   aplasta MAS cuanto mas negativo: NORMAL %.2f | FAST(env=0) %.2f | FAST defecto %.2f"
           " | FAST(env=1) %.2f dB\n", norm, f10, fDef, f1);
    CHECK(fabs(fDef - f1) < 0.4, "el aplastamiento de DEFECTO equivale a det_fast=1 ms",
          fDef, f1, 0.4);
    CHECK(fDef < norm - 0.5, "FAST de defecto aplasta MAS que el NORMAL (sin env)", fDef - norm,
          -2.2, 0.8);
    CHECK(f1 < f10 - 0.5, "con 1 ms el FAST se come MAS el pico que con 10 ms", f1 - f10, -1.0, 0.6);
    CHECK(f1 < norm - 0.5, "FAST(1 ms) aplasta MAS que el NORMAL (lo que pide el usuario)",
          f1 - norm, -1.0, 0.6);
    CHECK(fabs(f10 - norm) < 0.6, "con 10 ms FAST y NORMAL son casi iguales (la queja oida)",
          f10 - norm, 0.0, 0.6);
  }

  printf("\n  == resumen ==\n");
  printf("     t_clamp NORMAL %.2f ms | FAST balistica larga %.2f ms | FAST defecto %.2f ms\n",
         tNorm10, tFast10, tFastDef);
  printf("     el boton FAST + XXL_CMP_DET_FAST=1 cambia la SALIDA de verdad; el nivel final\n");
  printf("     (la ley) no cambia en ninguna combinacion.\n");
  printf("     (%d aviso(s))\n", warns);
  printf(fails ? "\nprobe_fast: HAY FALLOS\n" : "\nprobe_fast: TODO OK\n");
  return fails;
}
