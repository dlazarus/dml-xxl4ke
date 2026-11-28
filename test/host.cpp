// Mini-host CLAP de pruebas para el Apolo XXL 4k E: carga el .clap, ejercita
// params/state/proceso y renderiza la GUI a PNG.
// F0: pasamano. Las pruebas de EQ/dinámica/ruteo/link llegan con F2/F3.
#include <dlfcn.h>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <cstdint>
#include <vector>
#include <string>
#include <algorithm>

#include "../src/params.h"
#include "../src/dsp.h"      // mkFullDb(): la expected de ganancia depende del make-up

#include <clap/entry.h>
#include <clap/host.h>
#include <clap/events.h>
#include <clap/audio-buffer.h>
#include <clap/process.h>
#include <clap/stream.h>
#include <clap/factory/plugin-factory.h>
#include <clap/ext/audio-ports.h>
#include <clap/ext/params.h>
#include <clap/ext/gui.h>
#include <clap/ext/state.h>

static int g_fail = 0;
#define CHECK(cond, msg)                                            \
  do {                                                              \
    if (cond) printf("  ok   : %s\n", msg);                         \
    else { printf("  FALLO: %s\n", msg); g_fail = 1; }              \
  } while (0)

static uint32_t zero_size(const clap_input_events_t *) { return 0; }
static const clap_event_header_t *zero_get(const clap_input_events_t *, uint32_t) { return nullptr; }
static const clap_input_events_t EMPTYQ = {nullptr, zero_size, zero_get};

static int g_pushed = 0;
static bool out_push(const clap_output_events_t *, const clap_event_header_t *h) {
  if (h->type == CLAP_EVENT_PARAM_VALUE) g_pushed++;
  return true;
}
static const clap_output_events_t OUTQ = {nullptr, out_push};

static const void *host_getExt(const clap_host_t *, const char *) { return nullptr; }
static void host_noop(const clap_host_t *) {}
static void host_noop2(const clap_host_t *) {}
static void host_noop3(const clap_host_t *) {}
static const clap_host_t HOST = {
    CLAP_VERSION, nullptr, "clap_host_test", "Apolo", "", "0.1",
    host_getExt, host_noop, host_noop2, host_noop3,
};

struct MemOut { std::string s; };
static int64_t mo_write(const clap_ostream_t *st, const void *b, uint64_t n) {
  ((MemOut *)st->ctx)->s.append((const char *)b, n);
  return (int64_t)n;
}
struct MemIn { const char *p; size_t n, off; };
static int64_t mi_read(const clap_istream_t *st, void *b, uint64_t n) {
  MemIn *m = (MemIn *)st->ctx;
  size_t r = (m->n - m->off) < n ? (m->n - m->off) : n;
  memcpy(b, m->p + m->off, r);
  m->off += r;
  return (int64_t)r;
}

struct InQueue {
  clap_event_param_value_t evs[12];
  int n;
  static uint32_t size(const clap_input_events_t *q) { return ((InQueue *)q->ctx)->n; }
  static const clap_event_header_t *get(const clap_input_events_t *q, uint32_t i) {
    auto *self = (InQueue *)q->ctx;
    return &self->evs[i].header;
  }
};
static void fillEv(clap_event_param_value_t &e, int id, double v) {
  memset(&e, 0, sizeof e);
  e.header.size = sizeof e;
  e.header.type = CLAP_EVENT_PARAM_VALUE;
  e.header.time = 0;
  e.header.space_id = CLAP_CORE_EVENT_SPACE_ID;
  e.param_id = id;
  e.note_id = -1; e.port_index = -1; e.channel = -1; e.key = -1;
  e.value = v;
}

static double rms(const float *p, uint32_t n) {
  double s = 0;
  for (uint32_t i = 0; i < n; ++i) s += (double)p[i] * p[i];
  return sqrt(s / n);
}
static bool finiteBuf(const float *p, uint32_t n) {
  for (uint32_t i = 0; i < n; ++i) if (!std::isfinite(p[i])) return false;
  return true;
}

int main(int argc, char **argv) {
  const char *path = argc > 1 ? argv[1] : "xxl4ke.clap";
  printf("== Apolo XXL 4k E :: mini-host CLAP (F0 pasamano) ==\n");

  void *lib = dlopen(path, RTLD_NOW);
  if (!lib) { printf("dlopen: %s\n", dlerror()); return 1; }
  auto entry = (const clap_plugin_entry_t *)dlsym(lib, "clap_entry");
  CHECK(entry != nullptr, "simbolo clap_entry");
  if (!entry) return 1;
  CHECK(entry->init(path), "entry.init");
  auto factory = (const clap_plugin_factory_t *)entry->get_factory(CLAP_PLUGIN_FACTORY_ID);
  CHECK(factory != nullptr, "factory clap.plugin-factory");
  if (!factory) return 1;
  CHECK(factory->get_plugin_count(factory) == 1, "1 plugin en el factory");
  const clap_plugin_descriptor_t *desc = factory->get_plugin_descriptor(factory, 0);
  CHECK(desc && !strcmp(desc->id, "com.apolo.xxl4ke"), "descriptor com.apolo.xxl4ke");
  const clap_plugin_t *p = factory->create_plugin(factory, &HOST, "com.apolo.xxl4ke");
  CHECK(p != nullptr, "create_plugin");
  if (!p) return 1;
  CHECK(p->init(p), "plugin.init");

  auto ports = (const clap_plugin_audio_ports_t *)p->get_extension(p, CLAP_EXT_AUDIO_PORTS);
  auto prm = (const clap_plugin_params_t *)p->get_extension(p, CLAP_EXT_PARAMS);
  auto stx = (const clap_plugin_state_t *)p->get_extension(p, CLAP_EXT_STATE);
  auto gui = (const clap_plugin_gui_t *)p->get_extension(p, CLAP_EXT_GUI);
  CHECK(ports && prm && stx && gui, "extensiones audio-ports/params/state/gui");
  CHECK(gui && gui->is_api_supported(p, CLAP_WINDOW_API_X11, false), "gui soporta x11 embebido");

  clap_audio_port_info_t pi{};
  CHECK(ports->count(p, true) == 1 && ports->get(p, 0, true, &pi) &&
            pi.channel_count == 2 && (pi.flags & CLAP_AUDIO_PORT_IS_MAIN),
        "puerto de entrada stereo principal");
  CHECK(prm->count(p) == P_NPARAMS, "37 parametros (sesión 3: fuera CMP_IN/EXP_IN/DRIVE_ON)");

  // rango/default coherentes en las fichas
  bool infosOk = true;
  for (uint32_t i = 0; i < P_NPARAMS; ++i) {
    clap_param_info_t info{};
    if (!prm->get_info(p, i, &info) || info.id != i ||
        info.min_value >= info.max_value ||
        info.default_value < info.min_value || info.default_value > info.max_value)
      infosOk = false;
  }
  CHECK(infosOk, "fichas de los 37 params (id, rango, default) validas");

  // ids y nombres UNICOS: un duplicado (o una tabla desalineada) se ve en el
  // host como "el parametro aparece dos veces" y la automation apunta a dos
  // sitios. En la sesion 3 paso justo eso, pero generado desde test/make_rpp.py.
  bool uniqOk = true;
  for (uint32_t i = 0; i < P_NPARAMS && uniqOk; ++i) {
    clap_param_info_t a{}, b{};
    prm->get_info(p, i, &a);
    for (uint32_t j = i + 1; j < P_NPARAMS; ++j) {
      prm->get_info(p, j, &b);
      if (a.id == b.id || !strcmp(a.name, b.name)) { uniqOk = false; break; }
    }
  }
  CHECK(uniqOk, "ids y nombres de los 37 params unicos (sin duplicados en el host)");

  CHECK(p->activate(p, 44100.0, 16, 512), "activate 44.1k");
  CHECK(p->start_processing(p), "start_processing");

  const uint32_t N = 1024;
  static float inL[N], inR[N], outL[N], outR[N];
  float *inD[2] = {inL, inR};
  float *outD[2] = {outL, outR};
  clap_audio_buffer_t inB = {inD, nullptr, 2, 0, 0};
  clap_audio_buffer_t outB = {outD, nullptr, 2, 0, 0};

  for (uint32_t i = 0; i < N; ++i) {
    double s = 0.707 * sin(2 * M_PI * 1000.0 * i / 44100.0);
    inL[i] = (float)s;
    inR[i] = (float)(s * 0.5);          // L/R distintos: pasamano no debe mezclar
  }
  auto mkProc = [&](const clap_input_events_t *in) {
    static clap_process_t pr;
    memset(&pr, 0, sizeof pr);
    pr.steady_time = 0;
    pr.frames_count = N;
    pr.audio_inputs = &inB;
    pr.audio_outputs = &outB;
    pr.audio_inputs_count = 1;
    pr.audio_outputs_count = 1;
    pr.in_events = in;
    pr.out_events = &OUTQ;
    return pr;
  };

  memset(outL, 0, sizeof outL); memset(outR, 0, sizeof outR);
  clap_process_t pr = mkProc(&EMPTYQ);
  CHECK(p->process(p, &pr) == CLAP_PROCESS_CONTINUE, "process (default)");
  CHECK(finiteBuf(outL, N) && finiteBuf(outR, N), "salida finita (default)");

  // F0: pasamano exacto canal a canal
  double maxErrL = 0, maxErrR = 0;
  for (uint32_t i = 0; i < N; ++i) {
    maxErrL = std::max(maxErrL, fabs((double)outL[i] - inL[i]));
    maxErrR = std::max(maxErrR, fabs((double)outR[i] - inR[i]));
  }
  printf("       pasamano: err max L=%.2e R=%.2e\n", maxErrL, maxErrR);
  CHECK(maxErrL < 1e-6 && maxErrR < 1e-6, "pasamano exacto L y R (F0)");

  // Con params de dinámica movidos pero DYN_IN=0 sigue el pasamano; y con
  // DYN_IN=1 la dinámica E responde (make-up + GR de ley sobre la senoidal).
  {
    InQueue iq{};
    iq.n = 10;
    //          TRIM DRIVE HPF LPF DYN_IN DYN_TO RATIO CMP_THR CMP_REL CMP_FATK
    // (DRIVE=0: el pote en 0 = OFF, sin botón dedicado)
    double vals[10] = {0, 0, 0, 0, 0, 0, 8, -12, 0.8, 1};
    for (int i = 0; i < 10; ++i) fillEv(iq.evs[i], i, vals[i]);
    const clap_input_events_t INQ = {&iq, InQueue::size, InQueue::get};
    clap_process_t pr2 = mkProc(&INQ);
    memset(outL, 0, sizeof outL); memset(outR, 0, sizeof outR);
    p->process(p, &pr2);
    clap_process_t idle0 = mkProc(&EMPTYQ);
    p->process(p, &idle0);
    double e = 0;
    for (uint32_t i = 0; i < N; ++i) {
      e = std::max(e, fabs((double)outL[i] - inL[i]));
      e = std::max(e, fabs((double)outR[i] - inR[i]));
    }
    CHECK(e < 1e-6, "params de dinamica con DYN off: sigue pasamano");
    double v = 0;
    prm->get_value(p, P_CMP_THR, &v);
    CHECK(v == -12, "get_value refleja el evento param del host");

    // DYN_IN on: senoidal -3 dBFS, thr -12 dBFS (= +6 VU), R=8, FAST.
    // El make-up se deriva del RANGO del pote (ahora -38..-8 dBFS, o sea -20..+10
    // VU con 0 dB VU = -18 dBFS): mk = full*(hi - thr)/(hi - lo) = full*4/30.
    //   x = +9 por encima del umbral -> GR = (1-1/8)*9 = 7.875 -> neta = mk - GR
    const double hi = PARAM_DEFS[P_CMP_THR].max, lo = PARAM_DEFS[P_CMP_THR].min;
    const double mk = mkFullDb() * (hi - (-12.0)) / (hi - lo);
    const double wantNet = mk - 7.875;
    InQueue iq1{}; iq1.n = 1;
    fillEv(iq1.evs[0], P_DYN_IN, 1.0);   // DYN_IN on = compresor + gate/expander
    const clap_input_events_t INQ1 = {&iq1, InQueue::size, InQueue::get};
    clap_process_t prD = mkProc(&INQ1);
    p->process(p, &prD);
    clap_process_t idleD = mkProc(&EMPTYQ);
    for (int k = 0; k < 8; ++k) p->process(p, &idleD);   // ~0.19 s: regimen
    double sq = 0;
    for (uint32_t i = 0; i < N; ++i) sq += (double)outL[i] * (double)outL[i];
    double gainDb = 10 * log10(sq / (N * 0.5 * 0.5));    // RMS_out^2 / RMS_in^2
    printf("       DYN on: ganancia neta medida = %+.2f dB (esperado %+.2f, mk full %.1f dB)\n",
           gainDb, wantNet, mkFullDb());
    char mkmsg[96];
    snprintf(mkmsg, sizeof mkmsg, "DYN on: ganancia neta = mk-GR (%+.2f dB)", wantNet);
    CHECK(std::fabs(gainDb - wantNet) < 0.6, mkmsg);

    // todo fuera de circuito: vuelve el pasamano
    InQueue iq2{}; iq2.n = 4;
    int ids[4] = { P_DYN_IN, P_RATIO, P_CMP_THR, P_CMP_REL };
    double rv[4] = { 0, 2, 0, 0.5 };
    for (int i = 0; i < 4; ++i) fillEv(iq2.evs[i], ids[i], rv[i]);
    const clap_input_events_t INQ2 = {&iq2, InQueue::size, InQueue::get};
    clap_process_t prR = mkProc(&INQ2);
    p->process(p, &prR);
    clap_process_t idleR = mkProc(&EMPTYQ);
    p->process(p, &idleR);
    memset(outL, 0, sizeof outL); memset(outR, 0, sizeof outR);
    clap_process_t prR2 = mkProc(&EMPTYQ);
    p->process(p, &prR2);
    e = 0;
    for (uint32_t i = 0; i < N; ++i) {
      e = std::max(e, fabs((double)outL[i] - inL[i]));
      e = std::max(e, fabs((double)outR[i] - inR[i]));
    }
    CHECK(e < 1e-6, "DYN off de nuevo: pasamano exacto");

    // DRIVE subido (0.8): salida finita y NO lineal (difiere del pasamano); al
    // bajar el pote a 0 (= OFF en las 7h) vuelve la recta
    InQueue iqD{}; iqD.n = 1;
    fillEv(iqD.evs[0], P_DRIVE, 0.8);
    const clap_input_events_t INQD = {&iqD, InQueue::size, InQueue::get};
    clap_process_t prD2 = mkProc(&INQD);
    p->process(p, &prD2);
    clap_process_t idleD2 = mkProc(&EMPTYQ);
    for (int k = 0; k < 3; ++k) p->process(p, &idleD2);
    CHECK(finiteBuf(outL, N) && finiteBuf(outR, N), "DRIVE on: salida finita");
    double eD = 0;
    for (uint32_t i = 0; i < N; ++i) eD = std::max(eD, fabs((double)outL[i] - inL[i]));
    CHECK(eD > 0.01, "DRIVE on: senal modificada (no pasamano)");
    InQueue iqD0{}; iqD0.n = 1;
    fillEv(iqD0.evs[0], P_DRIVE, 0.0);      // OFF
    const clap_input_events_t INQD0 = {&iqD0, InQueue::size, InQueue::get};
    clap_process_t prD3 = mkProc(&INQD0);
    p->process(p, &prD3);
    memset(outL, 0, sizeof outL); memset(outR, 0, sizeof outR);
    clap_process_t prD4 = mkProc(&EMPTYQ);
    p->process(p, &prD4);
    eD = 0;
    for (uint32_t i = 0; i < N; ++i) {
      eD = std::max(eD, fabs((double)outL[i] - inL[i]));
      eD = std::max(eD, fabs((double)outR[i] - inR[i]));
    }
    CHECK(eD < 1e-6, "DRIVE off: pasamano exacto de nuevo");
  }

  // mono-in: 1 canal de entrada, 2 de salida (sale por L la misma señal)
  {
    float *in1[1] = {inL};
    clap_audio_buffer_t inM = {in1, nullptr, 1, 0, 0};
    clap_process_t pm = mkProc(&EMPTYQ);
    pm.audio_inputs = &inM;
    memset(outL, 0, sizeof outL); memset(outR, 0, sizeof outR);
    p->process(p, &pm);
    double e = 0;
    for (uint32_t i = 0; i < N; ++i) {
      e = std::max(e, fabs((double)outL[i] - inL[i]));
      e = std::max(e, fabs((double)outR[i] - inL[i]));
    }
    CHECK(e < 1e-6, "mono-in: la misma senal sale por L y R");
  }

  // POWER off = bypass PURO: EQ a tope sigue pasando recta (solo fader/Ø)
  {
    InQueue iq{};
    iq.n = 2;
    fillEv(iq.evs[0], P_HF_GAIN, 18.0);   // HF gain +18
    fillEv(iq.evs[1], P_POWER, 0.0);      // POWER off
    const clap_input_events_t INQ = {&iq, InQueue::size, InQueue::get};
    clap_process_t pr2 = mkProc(&INQ);
    memset(outL, 0, sizeof outL); memset(outR, 0, sizeof outR);
    p->process(p, &pr2);
    clap_process_t idleB = mkProc(&EMPTYQ);
    p->process(p, &idleB);
    double e = 0;
    for (uint32_t i = 0; i < N; ++i) e = std::max(e, fabs((double)outL[i] - inL[i]));
    CHECK(e < 1e-3, "POWER off: bypass puro con EQ+18 (err<1e-3)");
    // POWER on otra vez + EQ a 0
    InQueue iq2{}; iq2.n = 2;
    fillEv(iq2.evs[0], P_HF_GAIN, 0.0); fillEv(iq2.evs[1], P_POWER, 1.0);
    const clap_input_events_t INQ2 = {&iq2, InQueue::size, InQueue::get};
    clap_process_t pr3 = mkProc(&INQ2);
    p->process(p, &pr3);
  }

  CHECK(g_pushed == 0, "no se re-emiten eventos que envió el host");

  // value_to_text representativo
  char buf[64];
  prm->value_to_text(p, P_TRIM, 5.0, buf, sizeof buf);
  CHECK(!strcmp(buf, "+5.0 dB"), "value_to_text trim +5.0 dB");
  prm->value_to_text(p, P_HPF, 0.0, buf, sizeof buf);
  CHECK(!strcmp(buf, "OUT"), "value_to_text hpf OUT");
  prm->value_to_text(p, P_LPF, 0.0, buf, sizeof buf);
  CHECK(!strcmp(buf, "OUT"), "value_to_text lpf OUT");
  prm->value_to_text(p, P_LPF, 1.0, buf, sizeof buf);
  CHECK(!strcmp(buf, "3000 Hz"), "value_to_text lpf fondo = 3000 Hz (ley invertida)");
  prm->value_to_text(p, P_DRIVE, 0.0, buf, sizeof buf);
  CHECK(!strcmp(buf, "OFF"), "value_to_text drive 0 = OFF");
  prm->value_to_text(p, P_RATIO, 4.0, buf, sizeof buf);
  CHECK(!strcmp(buf, "4.0 : 1"), "value_to_text ratio 4.0 : 1");
  prm->value_to_text(p, P_RATIO, 20.0, buf, sizeof buf);
  CHECK(!strcmp(buf, "LIMIT"), "value_to_text ratio LIMIT");
  prm->value_to_text(p, P_DYN_TO, 1.0, buf, sizeof buf);
  CHECK(!strcmp(buf, "E"), "value_to_text dyn to E");
  prm->value_to_text(p, P_HF_FREQ, 10000.0, buf, sizeof buf);
  CHECK(!strcmp(buf, "10 kHz"), "value_to_text hf freq 10 kHz");
  prm->value_to_text(p, P_OUT_FADER, -80.0, buf, sizeof buf);
  CHECK(!strcmp(buf, "-inf"), "value_to_text fader -inf");
  prm->value_to_text(p, P_OS, 1.0, buf, sizeof buf);
  CHECK(!strcmp(buf, "OS x4 On"), "value_to_text OS On");
  prm->value_to_text(p, P_HMF_Q, 3.0, buf, sizeof buf);
  CHECK(!strcmp(buf, "Q 3.00"), "value_to_text hmf Q 3.00 (techo original)");

  // text_to_value
  double tv = 0;
  CHECK(prm->text_to_value(p, P_TRIM, "+3.5", &tv) && tv == 3.5, "text_to_value trim +3.5");
  CHECK(prm->text_to_value(p, P_EXP_MODE, "EXPANDER", &tv) && tv == 1, "text_to_value EXPANDER");
  CHECK(prm->text_to_value(p, P_HPF, "OUT", &tv) && tv == 0, "text_to_value hpf OUT");
  CHECK(prm->text_to_value(p, P_HF_FREQ, "8 kHz", &tv) && tv == 8000, "text_to_value '8 kHz'");
  CHECK(prm->text_to_value(p, P_LF_FREQ, "120", &tv) && tv == 120, "text_to_value lf 120 Hz");
  // topes del frontal de consola: HF <= 16 k, HMF <= 7 k, LMF 200..2500, LF >= 30
  CHECK(!prm->text_to_value(p, P_HF_FREQ, "18 kHz", &tv), "HF 18 kHz fuera de rango (max 16 k)");
  CHECK(!prm->text_to_value(p, P_HMF_FREQ, "9 kHz", &tv), "HMF 9 kHz fuera de rango (max 7 k)");
  CHECK(!prm->text_to_value(p, P_HMF_Q, "4.5", &tv), "Q 4.5 fuera de rango (max 3)");

  // state round-trip
  {
    InQueue iq{};
    iq.n = 5;
    int ids[5] = { P_TRIM, P_DRIVE, P_RATIO, P_LMF_FREQ, P_HF_BELL };
    double vals[5] = {-8.5, 0.75, 9, 1450, 1};   // trim, drive, ratio, lmf freq, hf bell
    for (int i = 0; i < 5; ++i) fillEv(iq.evs[i], ids[i], vals[i]);
    const clap_input_events_t INQ = {&iq, InQueue::size, InQueue::get};
    clap_process_t prS = mkProc(&INQ);
    p->process(p, &prS);
  }
  MemOut mo;
  clap_ostream_t ost = {&mo, mo_write};
  CHECK(stx->save(p, &ost) && mo.s.find("xxl4ke2") == 0, "state.save (xxl4ke2)");
  {
    InQueue iq{};
    iq.n = 5;
    int ids2[5] = { P_TRIM, P_DRIVE, P_RATIO, P_LMF_FREQ, P_HF_BELL };
    double zeros[5] = {0, 0, 1, 200, 0};
    for (int i = 0; i < 5; ++i) fillEv(iq.evs[i], ids2[i], zeros[i]);
    const clap_input_events_t INQ = {&iq, InQueue::size, InQueue::get};
    clap_process_t prR = mkProc(&INQ);
    p->process(p, &prR);
  }
  MemIn mi{mo.s.data(), mo.s.size(), 0};
  clap_istream_t ist = {&mi, mi_read};
  CHECK(stx->load(p, &ist), "state.load");
  double v = 0;
  prm->get_value(p, P_TRIM, &v);
  CHECK(v == -8.5, "trim restaurado desde state");
  prm->get_value(p, P_LMF_FREQ, &v);
  CHECK(v == 1450, "lmf freq restaurado desde state");

  // GUI PNG offscreen
  auto render = (int (*)(const char *, const double *, const double *))
      dlsym(lib, "apolo_xxl4ke_render_png");
  CHECK(render != nullptr, "simbolo apolo_xxl4ke_render_png");
  if (render) {
    double shown[P_NPARAMS];
    for (int i = 0; i < P_NPARAMS; ++i) shown[i] = PARAM_DEFS[i].def;
    shown[P_OS] = 1;        // OS on: halo rojo en el logo
    shown[P_DYN_IN] = 1;
    shown[P_CMP_THR] = -15; // umbral abajo: los knobs se mueven del default
    shown[P_EXP_THR] = -5; shown[P_EXP_RANGE] = 18;
    shown[P_HF_GAIN] = 12; shown[P_HMF_GAIN] = -6; shown[P_LMF_GAIN] = 8;
    shown[P_LF_GAIN] = -4; shown[P_LPF] = 0.6; shown[P_HPF] = 0.4;
    shown[P_HMF_Q] = 2.2; shown[P_LMF_Q] = 0.8;
    shown[P_DRIVE] = 0.55;
    // medidor doble: COMP 12 dB, GATE 6 dB, OVL encendido
    double mm[4] = { 12.0, 6.0, 1.0, -8.0 };   // comp GR, gate GR, OVL, peak dBFS
    CHECK(render("gui_preview.png", shown, mm) == 0, "render gui_preview.png");
    CHECK(render("gui_default.png", nullptr, nullptr) == 0, "render gui_default.png");
  }

  p->stop_processing(p);
  p->deactivate(p);
  p->destroy(p);
  entry->deinit();
  dlclose(lib);

  printf(g_fail ? "\nRESULTADO: HAY FALLOS\n" : "\nRESULTADO: TODO OK\n");
  return g_fail;
}
