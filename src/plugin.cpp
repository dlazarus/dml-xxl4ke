// ---------------------------------------------------------------------------
// Apolo XXL 4k E — channel strip estéreo SSL 4000 E ('242 Black EQ) en CLAP.
// 39 parámetros (ids 0..38, ver params.h), state "xxl4ke2", GUI X11 y render PNG.
// Estructura CLAP/X11 calcada de ../ssl-bus-comp y ../1073 (probado en REAPER).
// ---------------------------------------------------------------------------
#include <clap/entry.h>
#include <clap/plugin.h>
#include <clap/factory/plugin-factory.h>
#include <clap/host.h>
#include <clap/id.h>
#include <clap/events.h>
#include <clap/audio-buffer.h>
#include <clap/stream.h>
#include <clap/ext/audio-ports.h>
#include <clap/ext/params.h>
#include <clap/ext/gui.h>
#include <clap/ext/state.h>
#include <clap/ext/log.h>

#include "params.h"
#include "dsp.h"
#include "gui.h"
#include "layout.h"

#include <atomic>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <strings.h>
#include <mutex>
#include <vector>

static const char *const PLUGIN_FEATURES[] = {
    CLAP_PLUGIN_FEATURE_AUDIO_EFFECT, CLAP_PLUGIN_FEATURE_EQUALIZER,
    CLAP_PLUGIN_FEATURE_COMPRESSOR, CLAP_PLUGIN_FEATURE_STEREO, nullptr};

static const clap_plugin_descriptor_t PLUGIN_DESC = {
    CLAP_VERSION,
    "com.dml.xxl4ke",            // 2-dic: id renombrado junto al nombre (antes com.apolo.xxl4ke;
                                 // limpieza total decidida por el titular; ver ESPEC 1)
    "DML XXL 4k E",              // 2-dic: renombrado Apolo -> DML (decisión del titular)
    "DML",
    "", "", "",
    DML_VERSION,  // version (macro en layout.h)
    "Channel strip estereo estilo SSL SL 4000 E (242 Black EQ + dinamica E)",
    PLUGIN_FEATURES,
};

struct MyPlugin : UiSink {
  const clap_host_t *host = nullptr;
  const clap_host_params_t *hostParams = nullptr;
  const clap_host_log_t *hostLog = nullptr;

  std::atomic<double> values[P_NPARAMS];
  double snap[P_NPARAMS] = {};
  XxlDSP dsp;

  bool running = false;

  std::mutex qm;
  std::vector<std::pair<clap_id, double>> queue;

  std::vector<double> bufL, bufR;   // conversión float<->double
  std::vector<double> rawL, rawR;   // copia cruda, solo mientras POWER está cruzando
  double pwrWet = 1.0;              // POWER con crossfade: 1 = procesado, 0 = bypass puro

  Editor *editor = nullptr;

  MyPlugin() {
    for (int i = 0; i < P_NPARAMS; ++i) {
      values[i].store(PARAM_DEFS[i].def);
      snap[i] = PARAM_DEFS[i].def;
    }
  }

  void log(const char *m) {
    if (hostLog && hostLog->log) hostLog->log(host, CLAP_LOG_PLUGIN_MISBEHAVING, m);
  }

  // ---- UiSink (hilo GUI)
  double value(int id) override { return values[id].load(); }
  // Medidor DOBLE (F5): columna COMP = GR del compresor, columna GATE = reducción
  // del gate/expander, OVL con retención ~250 ms.
  void meters(double m[4]) override {
    double c = dsp.grCompDb, e = dsp.grExpDb;
    if (getenv("XXL_DEBUG")) {          // volcado de lo que ve la GUI (throttle 25)
      static unsigned long nmg = 0;
      if ((nmg++ % 25) == 0)
        fprintf(stderr, "[xxl] meters inst=%p comp=%.3g gate=%.3g ovl=%.3g pk=%.3g | dsp.grDb=%.3g\n",
                (void *)this, c < 0 ? 0.0 : c, e < 0 ? 0.0 : e, dsp.ovl ? 1.0 : 0.0,
                dsp.outPkDb(), dsp.grDb);
    }
    m[0] = c < 0 ? 0 : c;
    m[1] = e < 0 ? 0 : e;
    m[2] = dsp.ovl ? 1.0 : 0.0;
    m[3] = dsp.outPkDb();
  }
  void setValueFromGui(int id, double v) override {
    if (getenv("XXL_DEBUG"))
      fprintf(stderr, "[xxl] GUI->plugin inst=%p param %d (%s) = %.4g\n", (void *)this,
              id, PARAM_DEFS[id].name, v);
    values[id].store(v);
    {
      std::lock_guard<std::mutex> g(qm);
      queue.push_back({(clap_id)id, v});
    }
    if (hostParams && hostParams->request_flush) hostParams->request_flush(host);
    if (editor) editor->wake();
  }

  void refreshCoeffs() {
    for (int i = 0; i < P_NPARAMS; ++i) snap[i] = values[i].load();
    dsp.refresh(snap);   // POWER off = bypass puro se aplica en AP_process
  }
};

// ---------------------------------------------------------------------------
// clap.audio-processor
// ---------------------------------------------------------------------------
static bool AP_activate(const clap_plugin_t *p, double sr, uint32_t, uint32_t) {
  MyPlugin *m = (MyPlugin *)p->plugin_data;
  if (getenv("XXL_DEBUG"))
    fprintf(stderr, "[xxl] activate sr=%.1f inst=%p\n", sr, (void *)m);
  m->dsp.setSampleRate(sr);
  m->dsp.reset();
  m->refreshCoeffs();
  m->pwrWet = m->snap[P_POWER] > 0.5 ? 1.0 : 0.0;   // arranque: sin rampa pendiente
  return true;
}
static bool AP_start(const clap_plugin_t *p) { ((MyPlugin *)p->plugin_data)->running = true; return true; }
static void AP_stop(const clap_plugin_t *p) { ((MyPlugin *)p->plugin_data)->running = false; }
static void AP_reset(const clap_plugin_t *p) {
  MyPlugin *m = (MyPlugin *)p->plugin_data;
  m->dsp.reset();
}

static void emitQueue(const clap_output_events_t *out,
                      std::vector<std::pair<clap_id, double>> &q) {
  if (out && out->try_push) {
    for (auto &it : q) {
      clap_event_param_value_t ev = {};
      ev.header.size = sizeof ev;
      ev.header.type = CLAP_EVENT_PARAM_VALUE;
      ev.header.time = 0;
      ev.header.space_id = CLAP_CORE_EVENT_SPACE_ID;
      ev.header.flags = CLAP_EVENT_IS_LIVE;
      ev.param_id = it.first;
      ev.cookie = nullptr;
      ev.note_id = -1;
      ev.port_index = -1;
      ev.channel = -1;
      ev.key = -1;
      ev.value = it.second;
      out->try_push(out, &ev.header);
    }
  }
  q.clear();
}

static clap_process_status AP_process(const clap_plugin_t *p, const clap_process_t *pr) {
  MyPlugin *m = (MyPlugin *)p->plugin_data;

  if (getenv("XXL_DEBUG")) {
    static unsigned long nblk = 0;
    if ((nblk++ % 250) == 0)
      fprintf(stderr, "[xxl] process frames=%d inst=%p running=%d grDb=%.3g power=%.3g dyn=%.3g thr=%.3g\n",
              (int)pr->frames_count, (void *)m, (int)m->running, m->dsp.grDb,
              m->values[P_POWER].load(), m->values[P_DYN_IN].load(),
              m->values[P_CMP_THR].load());
  }
  const clap_input_events_t *in = pr->in_events;
  if (in) {
    uint32_t n = in->size(in);
    for (uint32_t i = 0; i < n; ++i) {
      const clap_event_header_t *h = in->get(in, i);
      if (!h) continue;
      if (h->space_id == CLAP_CORE_EVENT_SPACE_ID && h->type == CLAP_EVENT_PARAM_VALUE) {
        const clap_event_param_value_t *ev = (const clap_event_param_value_t *)h;
        if (ev->param_id < P_NPARAMS) {
          m->values[ev->param_id].store(ev->value);
          if (getenv("XXL_DEBUG"))
            fprintf(stderr, "[xxl] HOST->plugin param %d (%s) = %.4g\n",
                    (int)ev->param_id, PARAM_DEFS[ev->param_id].name, ev->value);
        }
      }
    }
  }
  {
    std::lock_guard<std::mutex> g(m->qm);
    if (!m->queue.empty()) emitQueue(pr->out_events, m->queue);
  }

  bool dirty = false;
  for (int i = 0; i < P_NPARAMS; ++i)
    if (m->values[i].load() != m->snap[i]) { dirty = true; break; }
  if (dirty) m->refreshCoeffs();

  if (pr->audio_outputs_count == 0 || !pr->audio_outputs) return CLAP_PROCESS_CONTINUE;
  clap_audio_buffer_t &outB = pr->audio_outputs[0];
  uint32_t nFrames = pr->frames_count;
  if (outB.data32 == nullptr) return CLAP_PROCESS_CONTINUE;

  const float *inL = nullptr, *inR = nullptr;
  if (pr->audio_inputs_count > 0 && pr->audio_inputs && pr->audio_inputs[0].data32) {
    const clap_audio_buffer_t &inB = pr->audio_inputs[0];
    inL = inB.data32[0];
    inR = inB.channel_count > 1 ? inB.data32[1] : inB.data32[0];
  }

  if (m->bufL.size() < nFrames) { m->bufL.resize(nFrames); m->bufR.resize(nFrames); }
  double *dL = m->bufL.data(), *dR = m->bufR.data();
  for (uint32_t i = 0; i < nFrames; ++i) {
    dL[i] = inL ? inL[i] : 0.0;
    dR[i] = inR ? inR[i] : 0.0;
  }
  double *ins[2] = {dL, dR};
  double *outs[2] = {dL, dR};      // in-place sobre el buffer temporal
  // POWER con CROSSFADE (sesion 6): el boton IN/OUT era un hard-switch mas — con
  // EQ/DRIVE/DYN puestos, el plugin suena MUY distinto del bypass y pasarse de uno a otro
  // de golpe hacia CLICK.  Las dos salidas se cruzan en XXL_POL_XFADE ms (6 ms de defecto).
  // POWER off = bypass PURO (sin drive, sin dinamica, sin EQ): solo fader y polaridad,
  // como en la mesa (ESPEC §4).
  const double pwrTgt = m->snap[P_POWER] > 0.5 ? 1.0 : 0.0;   // 1 = procesado, 0 = bypass
  const bool pwrMix = m->pwrWet != pwrTgt;
  const double gb = m->snap[P_OUT_FADER] <= -79.5 ? 0.0 : pow(10.0, m->snap[P_OUT_FADER] / 20.0);
  bool ranProc = false;
  if (m->pwrWet > 0.0 || pwrMix) {
    if (pwrMix) {                       // hay que conservar el crudo para el camino bypass
      if (m->rawL.size() < nFrames) { m->rawL.resize(nFrames); m->rawR.resize(nFrames); }
      memcpy(m->rawL.data(), dL, nFrames * sizeof(double));
      memcpy(m->rawR.data(), dR, nFrames * sizeof(double));
    }
    m->dsp.process(ins, outs, (int)nFrames);   // avanza tambien la rampa de polaridad
    ranProc = true;
  }
  // Polaridad del camino bypass: SAME rampa.  Si el DSP ya corrio este bloque se LEE
  // (polGain); si no, se AVANZA aqui (stepPolarity).  La aproximacion por bloque solo
  // importa si se mueven POWER y POLARIDAD a la vez.
  double gbL = gb, gbR = gb;
  if (ranProc) { gbL *= m->dsp.polGain(0); gbR *= m->dsp.polGain(1); }
  else { gbL *= m->dsp.stepPolarity(0); gbR *= m->dsp.stepPolarity(1); }

  if (pwrMix) {
    double ms = polXfadeMs();
    double r = ms > 0.0 ? 1.0 / (ms * 1e-3 * m->dsp.sampleRate()) : 1.0;
    double w = m->pwrWet;
    for (uint32_t i = 0; i < nFrames; ++i) {
      const double bL = m->rawL[i] * gbL, bR = m->rawR[i] * gbR;
      const double sm = w * w * (3.0 - 2.0 * w);
      dL[i] = bL + (dL[i] - bL) * sm;
      dR[i] = bR + (dR[i] - bR) * sm;
      if (w < pwrTgt) { w += r; if (w > pwrTgt) w = pwrTgt; }
      else if (w > pwrTgt) { w -= r; if (w < pwrTgt) w = pwrTgt; }
    }
    m->pwrWet = w;
  } else if (pwrTgt < 0.5) {
    for (uint32_t i = 0; i < nFrames; ++i) { dL[i] *= gbL; dR[i] *= gbR; }
  }
  float *oL = outB.data32[0], *oR = outB.channel_count > 1 ? outB.data32[1] : outB.data32[0];
  for (uint32_t i = 0; i < nFrames; ++i) {
    oL[i] = (float)dL[i];
    if (oR) oR[i] = (float)dR[i];
  }
  return CLAP_PROCESS_CONTINUE;
}

// ---------------------------------------------------------------------------
// clap.audio-ports
// ---------------------------------------------------------------------------
static uint32_t AP_num(const clap_plugin_t *, bool) { return 1; }
static bool AP_portInfo(const clap_plugin_t *, uint32_t index, bool,
                        clap_audio_port_info_t *info) {
  if (index > 0 || !info) return false;
  memset(info, 0, sizeof *info);
  info->id = 0;
  snprintf(info->name, sizeof info->name, "Stereo");
  info->flags = CLAP_AUDIO_PORT_IS_MAIN;
  info->channel_count = 2;
  info->port_type = nullptr;
  info->in_place_pair = CLAP_INVALID_ID;
  return true;
}
static const clap_plugin_audio_ports_t AUDIO_PORTS = {AP_num, AP_portInfo};

// ---------------------------------------------------------------------------
// clap.params
// ---------------------------------------------------------------------------
static uint32_t PR_count(const clap_plugin_t *) { return P_NPARAMS; }

static bool PR_getInfo(const clap_plugin_t *, uint32_t index, clap_param_info_t *info) {
  if (index >= P_NPARAMS || !info) return false;
  memset(info, 0, sizeof *info);
  info->id = index;
  info->flags = CLAP_PARAM_IS_AUTOMATABLE;
  if (PARAM_DEFS[index].stepped) info->flags |= CLAP_PARAM_IS_STEPPED;
  snprintf(info->name, sizeof info->name, "%s", PARAM_DEFS[index].name);
  info->min_value = PARAM_DEFS[index].min;
  info->max_value = PARAM_DEFS[index].max;
  info->default_value = PARAM_DEFS[index].def;
  return true;
}

static bool PR_getValue(const clap_plugin_t *p, clap_id id, double *out) {
  MyPlugin *m = (MyPlugin *)p->plugin_data;
  if (id >= P_NPARAMS || !out) return false;
  *out = m->values[id].load();
  return true;
}

static bool PR_valueToText(const clap_plugin_t *p, clap_id id, double v, char *buf, uint32_t cap) {
  if (id >= P_NPARAMS) return false;
  // HPF/LPF: el display del host da la frecuencia REAL del circuito, contando
  // los botones x3 // /3 (el dial de papel es fijo; el botón es el circuito).
  if (p && (id == P_HPF || id == P_LPF)) {
    MyPlugin *m = (MyPlugin *)p->plugin_data;
    double f = (id == P_HPF) ? hpfHzFromKnob(v) : lpfHzFromKnob(v);
    if (f > 0) {
      if (id == P_HPF && m->values[P_HPF_X3].load() > 0.5) f *= 3.0;
      if (id == P_LPF && m->values[P_LPF_D3].load() > 0.5) f /= 3.0;
      snprintf(buf, cap, "%.0f Hz", f);
      return true;
    }
  }
  if (paramToText((int)id, v, buf, cap)) return true;
  snprintf(buf, cap, "%.3f", v);
  return true;
}

static bool PR_textToValue(const clap_plugin_t *, clap_id id, const char *text, double *out) {
  return paramFromText((int)id, text, out);
}

static void PR_flush(const clap_plugin_t *p, const clap_input_events_t *,
                     const clap_output_events_t *out) {
  MyPlugin *m = (MyPlugin *)p->plugin_data;
  std::lock_guard<std::mutex> g(m->qm);
  emitQueue(out, m->queue);
  if (m->editor) m->editor->wake();
}

static const clap_plugin_params_t PARAMS = {
  PR_count, PR_getInfo, PR_getValue, PR_valueToText, PR_textToValue, PR_flush,
};

// ---------------------------------------------------------------------------
// clap.state ("xxl4ke1 <v0..v39>")
// ---------------------------------------------------------------------------
static bool ST_save(const clap_plugin_t *p, const clap_ostream_t *st) {
  MyPlugin *m = (MyPlugin *)p->plugin_data;
  char buf[1024];
  int n = snprintf(buf, sizeof buf, "xxl4ke2");   // v2: 37 params (sesión 3)
  for (int i = 0; i < P_NPARAMS && n < (int)sizeof buf - 20; ++i)
    n += snprintf(buf + n, sizeof buf - n, " %.9g", m->values[i].load());
  n += snprintf(buf + n, sizeof buf - n, "\n");
  return st->write(st, buf, n) == n;
}
static bool ST_load(const clap_plugin_t *p, const clap_istream_t *st) {
  if (getenv("XXL_DEBUG")) fprintf(stderr, "[xxl] state LOAD\n");
  MyPlugin *m = (MyPlugin *)p->plugin_data;
  char buf[1024];
  size_t off = 0;
  while (off < sizeof buf - 1) {
    int64_t r = st->read(st, buf + off, sizeof buf - 1 - off);
    if (r <= 0) break;
    off += (size_t)r;
  }
  buf[off] = 0;
  if (strncmp(buf, "xxl4ke2", 7) != 0) return false;
  double v[P_NPARAMS];
  for (int i = 0; i < P_NPARAMS; ++i) v[i] = PARAM_DEFS[i].def;
  const char *s = buf + 7;
  int got = 0;
  while (got < P_NPARAMS) {
    while (*s == ' ' || *s == '\t') s++;
    if (!*s || *s == '\n') break;
    char *end;
    double d = strtod(s, &end);
    if (end == s) break;
    v[got++] = d;
    s = end;
  }
  // Compat (F6.2 paso 1): los estados grabados con 37 params (pre-x3//3) son
  // validos; lo que falta (ids 37-38) se queda en su defecto (botones OFF).
  // Guardar guarda siempre los 39.  Menos de 37 = fichero viejo/incompleto: fuera.
  if (got < 37) return false;
  for (int i = 0; i < P_NPARAMS; ++i) {
    // basura/NaN/inf: el clamp NO protege (NaN no pasa ninguna comparacion) y un NaN
    // en un param envenena todo el audio y no vuelve.  Se RECHAZA el estado entero.
    if (!(v[i] >= -1e30 && v[i] <= 1e30)) {
      if (getenv("XXL_DEBUG")) fprintf(stderr, "[xxl] state load: valor ilegible en param %d\n", i);
      return false;
    }
    double lo = PARAM_DEFS[i].min, hi = PARAM_DEFS[i].max;
    if (v[i] < lo) v[i] = lo;
    if (v[i] > hi) v[i] = hi;
    m->values[i].store(v[i]);
    m->snap[i] = v[i];
  }
  // OJO con el orden (sesion 6): ANTES se hacian refreshCoeffs() + dsp.reset(), y el
  // reset cancelaba la rampa anti-pop que el propio refresh acaba de armar (y tiraba a
  // cero la energia del camino viejo) -> cargar un preset con audio sonando CLICKABA.
  // Ahora solo se refresca la configuracion:
  //  · instancia NUEVA (REAPER carga el state antes de activate): los estados internos ya
  //    estan a cero y eqCfgKnown=false, asi que la config se aplica DIRECTA y SIN rampas
  //    -> bit-identica a una instancia ajustada a mano (check en test/host.cpp).
  //  · instancia EN CALIENTE (cambio de preset con la pista sonando): el refresh detecta
  //    el cambio y cruza la EQ en XXL_EQ_XFADE y el pote de DRIVE en XXL_DRIVE_XF -> sin
  //    pop.  El estado interno (envolventes, memoria de filtros) NO se tira: es lo que
  //    hace falta para un A/B de presets sin golpe, y no forma parte del state.
  m->refreshCoeffs();
  if (m->editor) m->editor->wake();
  return true;
}
static const clap_plugin_state_t STATE = {ST_save, ST_load};

// ---------------------------------------------------------------------------
// clap.gui (x11)
// ---------------------------------------------------------------------------
static bool G_isApi(const clap_plugin_t *, const char *api, bool) {
  return api && !strcmp(api, CLAP_WINDOW_API_X11);
}
static bool G_pref(const clap_plugin_t *, const char **api, bool *floating) {
  *api = CLAP_WINDOW_API_X11;
  *floating = false;
  return true;
}
static bool G_create(const clap_plugin_t *p, const char *api, bool floating) {
  MyPlugin *m = (MyPlugin *)p->plugin_data;
  if (!api || strcmp(api, CLAP_WINDOW_API_X11) != 0) return false;
  if (m->editor) return false;
  if (getenv("XXL_DEBUG"))
    fprintf(stderr, "[xxl] editor create inst=%p api=%s\n", (void *)m, api);
  m->editor = Editor::create(m, floating);
  if (!m->editor) {
    m->log("DML XXL 4k E: no se pudo abrir la conexion X11");
    return false;
  }
  return true;
}
static void G_destroy(const clap_plugin_t *p) {
  if (getenv("XXL_DEBUG")) fprintf(stderr, "[xxl] editor destroy inst=%p\n", (void *)p->plugin_data);
  MyPlugin *m = (MyPlugin *)p->plugin_data;
  if (m->editor) { m->editor->destroy(); m->editor = nullptr; }
}
static bool G_getSize(const clap_plugin_t *, uint32_t *w, uint32_t *h) {
  *w = WIN_W; *h = WIN_H;
  return true;
}
static bool G_setParent(const clap_plugin_t *p, const clap_window_t *win) {
  MyPlugin *m = (MyPlugin *)p->plugin_data;
  if (!m->editor || !win || strcmp(win->api, CLAP_WINDOW_API_X11) != 0) return false;
  return m->editor->setParent((unsigned long)win->x11);
}
static bool G_setTransient(const clap_plugin_t *p, const clap_window_t *win) {
  MyPlugin *m = (MyPlugin *)p->plugin_data;
  if (!m->editor || !win || strcmp(win->api, CLAP_WINDOW_API_X11) != 0) return false;
  m->editor->setTransient((unsigned long)win->x11);
  return true;
}
static bool G_show(const clap_plugin_t *p) {
  MyPlugin *m = (MyPlugin *)p->plugin_data;
  if (!m->editor) return false;
  m->editor->show();
  return true;
}
static bool G_hide(const clap_plugin_t *p) {
  MyPlugin *m = (MyPlugin *)p->plugin_data;
  if (!m->editor) return false;
  m->editor->hide();
  return true;
}
static const clap_plugin_gui_t GUI = {
  G_isApi, G_pref, G_create, G_destroy, nullptr, G_getSize, nullptr, nullptr,
  nullptr, nullptr, G_setParent, G_setTransient, nullptr, G_show, G_hide,
};

// ---------------------------------------------------------------------------
// clap_plugin
// ---------------------------------------------------------------------------
static bool PL_init(const clap_plugin_t *p) {
  MyPlugin *m = (MyPlugin *)p->plugin_data;
  if (m->host && m->host->get_extension) {
    m->hostParams = (const clap_host_params_t *)m->host->get_extension(m->host, CLAP_EXT_PARAMS);
    m->hostLog = (const clap_host_log_t *)m->host->get_extension(m->host, CLAP_EXT_LOG);
  }
  return true;
}
static void PL_destroy(const clap_plugin_t *p) {
  if (getenv("XXL_DEBUG")) fprintf(stderr, "[xxl] destroy inst=%p\n", (void *)p->plugin_data);
  MyPlugin *m = (MyPlugin *)p->plugin_data;
  if (m->editor) { m->editor->destroy(); m->editor = nullptr; }
  delete m;
}
static void PL_deactivate(const clap_plugin_t *p) {
  MyPlugin *m = (MyPlugin *)p->plugin_data;
  if (m->editor) m->editor->wake();
}
static void PL_onMainThread(const clap_plugin_t *p) {
  MyPlugin *m = (MyPlugin *)p->plugin_data;
  if (m->editor) m->editor->wake();
}
static const void *PL_getExt(const clap_plugin_t *, const char *id) {
  if (!strcmp(id, CLAP_EXT_AUDIO_PORTS)) return &AUDIO_PORTS;
  if (!strcmp(id, CLAP_EXT_PARAMS)) return &PARAMS;
  if (!strcmp(id, CLAP_EXT_STATE)) return &STATE;
  if (!strcmp(id, CLAP_EXT_GUI)) return &GUI;
  return nullptr;
}

static const clap_plugin_t PLUGIN = {
  &PLUGIN_DESC, nullptr, PL_init, PL_destroy, AP_activate, PL_deactivate,
  AP_start, AP_stop, AP_reset, AP_process, PL_getExt, PL_onMainThread,
};

// ---------------------------------------------------------------------------
// factory + entry
// ---------------------------------------------------------------------------
static uint32_t F_count(const clap_plugin_factory_t *) { return 1; }
static const clap_plugin_descriptor_t *F_desc(const clap_plugin_factory_t *, uint32_t i) {
  return i == 0 ? &PLUGIN_DESC : nullptr;
}
static const clap_plugin_t *F_create(const clap_plugin_factory_t *, const clap_host_t *host,
                                     const char *pluginId) {
  if (strcmp(pluginId, PLUGIN_DESC.id) != 0) return nullptr;
  MyPlugin *m = new MyPlugin();
  m->host = host;
  clap_plugin_t *p = new clap_plugin_t(PLUGIN);
  p->plugin_data = m;
  return p;
}
static const clap_plugin_factory_t FACTORY = {F_count, F_desc, F_create};

static bool E_init(const char *) { return true; }
static void E_deinit() {}
static const void *E_getFactory(const char *id) {
  return !strcmp(id, CLAP_PLUGIN_FACTORY_ID) ? &FACTORY : nullptr;
}

extern "C" CLAP_EXPORT const clap_plugin_entry_t clap_entry = {
    CLAP_VERSION, E_init, E_deinit, E_getFactory,
};
