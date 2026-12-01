// probe_demos.cpp — las 10 demos del proyecto (F5.7.2), por el .clap de verdad.
//
// Relee `test/rt/demos_scenes.txt` (extraido de test-xxl4ke.rpp: nombre, wav,
// posicion, duracion, vol de item y el ESTADO llano "xxl4ke2 ..."), y por cada
// escena hace exactamente lo que hace REAPER al abrir el proyecto:
//
//   create_plugin -> init -> STATE.load (antes de activate) -> activate -> process
//
// Mide de la SALIDA: pico L/R, RMS, muestras >= |0.999| (clip) y el mayor salto
// entre muestras consecutivas (un POP del DSP se delata aqui).  Con esto se
// contrastan luego los medidores del plugin y del host en REAPER vivo, y se
// comprueba que ninguna pista clippea el master (Automute/«proteccion de
// picos» no debe saltar).
//
// Uso:  ./build/probe_demos build/dmlxxl4ke.clap test/rt/demos_scenes.txt Media

#include <dlfcn.h>
#include <cstdio>
#include <cstring>
#include <cmath>
#include <cstdlib>
#include <string>
#include <vector>
#include <algorithm>

#include "wavio.h"

#include <clap/entry.h>
#include <clap/host.h>
#include <clap/plugin.h>
#include <clap/factory/plugin-factory.h>
#include <clap/ext/state.h>

static int fails = 0;
static void CHECK(bool ok, const char *msg) {
  printf("  %-4s : %s\n", ok ? "ok" : "FALLO", msg);
  if (!ok) fails = 1;
}

static uint32_t zero_size(const clap_input_events_t *) { return 0; }
static const clap_event_header_t *zero_get(const clap_input_events_t *, uint32_t) { return nullptr; }
static const clap_input_events_t EMPTYQ = {nullptr, zero_size, zero_get};
static bool out_push(const clap_output_events_t *, const clap_event_header_t *) { return true; }
static const clap_output_events_t OUTQ = {nullptr, out_push};
static const void *host_getExt(const clap_host_t *, const char *) { return nullptr; }
static void host_noop(const clap_host_t *) {}
static const clap_host_t HOST = {
    CLAP_VERSION, nullptr, "probe_demos", "Apolo", "", "0.1",
    host_getExt, host_noop, host_noop, host_noop,
};

// istream de memoria para clap.state.load (el mismo camino que el <STATE> del .rpp)
static int64_t mem_read(const clap_istream_t *s, void *buf, uint64_t n) {
  std::string *p = (std::string *)s->ctx;
  if (p->empty()) return 0;
  size_t k = std::min<uint64_t>(n, p->size());
  memcpy(buf, p->data(), k);
  p->erase(0, k);
  return (int64_t)k;
}

struct Scene {
  std::string name, wav, state;
  double pos = 0, len = 0, vol = 1;
};

int main(int argc, char **argv) {
  const char *clapPath = argc > 1 ? argv[1] : "build/dmlxxl4ke.clap";
  const char *scenesPath = argc > 2 ? argv[2] : "test/rt/demos_scenes.txt";
  const char *mediaDir = argc > 3 ? argv[3] : "Media";
  const double SR = 48000.0;

  // leer escenas
  std::vector<Scene> scenes;
  FILE *sf = fopen(scenesPath, "rb");
  if (!sf) { printf("no puedo leer %s (generar con el extractor del .rpp)\n", scenesPath); return 2; }
  char line[2048];
  while (fgets(line, sizeof line, sf)) {
    if (line[0] == '\n') continue;
    // campos separados por TAB: name, wav, pos, len, vol, state
    Scene s;
    char *tok = strtok(line, "\t\n"); if (!tok) continue; s.name = tok;
    tok = strtok(nullptr, "\t\n"); if (!tok) continue; s.wav = tok;
    tok = strtok(nullptr, "\t\n"); if (!tok) continue; s.pos = atof(tok);
    tok = strtok(nullptr, "\t\n"); if (!tok) continue; s.len = atof(tok);
    tok = strtok(nullptr, "\t\n"); if (!tok) continue; s.vol = atof(tok);
    tok = strtok(nullptr, "\n");   if (!tok) continue; s.state = tok;
    scenes.push_back(s);
  }
  fclose(sf);
  printf("probe_demos: %zu escenas, .clap=%s, SR=%.0f\n\n", scenes.size(), clapPath, SR);
  CHECK(scenes.size() == 10, "10 escenas leidas del .rpp");

  void *lib = dlopen(clapPath, RTLD_NOW);
  if (!lib) { printf("dlopen: %s\n", dlerror()); return 2; }
  auto entry = (const clap_plugin_entry_t *)dlsym(lib, "clap_entry");
  if (!entry || !entry->init(clapPath)) { printf("entry.init fallo\n"); return 2; }
  auto factory = (const clap_plugin_factory_t *)entry->get_factory(CLAP_PLUGIN_FACTORY_ID);

  const uint32_t BLK = 1024;
  std::vector<float> bufL(BLK), bufR(BLK);
  int clipsTotal = 0;
  double worstJump = 0, worstPeak = 0;
  std::string worstName, worstJumpName;

  for (auto &s : scenes) {
    // instancia nueva por pista, como REAPER; el state entra ANTES de activate
    const clap_plugin_t *p = factory->create_plugin(factory, &HOST, "com.dml.xxl4ke");
    if (!p || !p->init(p)) { printf("FALLO: create/init (%s)\n", s.name.c_str()); fails = 1; continue; }
    auto st = (const clap_plugin_state_t *)p->get_extension(p, CLAP_EXT_STATE);
    bool stOk = false;
    if (st) {
      std::string data = s.state + "\n";
      clap_istream_t is = {&data, mem_read};
      stOk = st->load(p, &is);
    }
    CHECK(stOk, ("state load OK: " + s.name).c_str());
    if (!p->activate(p, SR, BLK, BLK)) { printf("FALLO activate %s\n", s.name.c_str()); fails = 1; continue; }
    p->start_processing(p);

    Wav w = wavRead((std::string(mediaDir) + "/" + s.wav).c_str());
    if (!w.ok) { printf("FALLO: no leo Media/%s\n", s.wav.c_str()); fails = 1; p->destroy(p); continue; }

    // POSITION es la posicion en la TIMELINE, no un offset en el fichero
    // (los items del .rpp llevan SOFFS 0): el fichero se lee desde muestra 0
    // durante s.len segundos.
    size_t start = 0, nAll = (size_t)(s.len * w.fs);
    if (nAll > w.x.size() / w.ch) nAll = w.x.size() / w.ch;

    double peakL = 0, peakR = 0, sumSq = 0;
    long nSamp = 0, clips = 0;
    double prevL = 0, prevR = 0, jump = 0;
    bool first = true;

    float *ip[2] = {nullptr, nullptr};
    float *op[2] = {bufL.data(), bufR.data()};
    std::vector<float> inL(BLK), inR(BLK);
    ip[0] = inL.data(); ip[1] = inR.data();

    for (size_t done = 0; done < nAll; done += BLK) {
      uint32_t n = (uint32_t)std::min<size_t>(BLK, nAll - done);
      for (uint32_t i = 0; i < n; ++i) {
        double a = w.x[(start + done + i) * w.ch] * s.vol;
        double b = w.ch > 1 ? w.x[(start + done + i) * w.ch + 1] * s.vol : a;
        inL[i] = (float)a; inR[i] = (float)b;
      }
      clap_audio_buffer_t ib = {ip, nullptr, 2, 0, 0}, ob = {op, nullptr, 2, 0, 0};
      clap_process_t pr{};
      pr.frames_count = n; pr.audio_inputs = &ib; pr.audio_outputs = &ob;
      pr.audio_inputs_count = 1; pr.audio_outputs_count = 1;
      pr.in_events = &EMPTYQ; pr.out_events = &OUTQ;
      if (p->process(p, &pr) != CLAP_PROCESS_CONTINUE) { printf("FALLO process %s\n", s.name.c_str()); fails = 1; break; }
      for (uint32_t i = 0; i < n; ++i) {
        double l = bufL[i], r = bufR[i];
        peakL = std::max(peakL, std::fabs(l));
        peakR = std::max(peakR, std::fabs(r));
        sumSq += l * l + r * r; nSamp += 2;
        if (std::fabs(l) >= 0.999 || std::fabs(r) >= 0.999) ++clips;
        if (!first) jump = std::max(jump, std::max(std::fabs(l - prevL), std::fabs(r - prevR)));
        prevL = l; prevR = r; first = false;
      }
    }
    double peak = std::max(peakL, peakR);
    double rms = nSamp ? std::sqrt(sumSq / (double)nSamp) : 0;
    double db = 20 * std::log10(std::max(peak, 1e-12));
    double rmsdb = 20 * std::log10(std::max(rms, 1e-12));
    printf("  %-28s pico %7.2f dBFS (%.4f)  RMS %7.2f dB  clips %3ld  salto max %.4f\n",
           s.name.c_str(), db, peak, rmsdb, clips, jump);
    clipsTotal += (int)clips;
    if (peak > worstPeak) { worstPeak = peak; worstName = s.name; }
    if (jump > worstJump) { worstJump = jump; worstJumpName = s.name; }
    p->stop_processing(p); p->deactivate(p); p->destroy(p);
  }

  printf("\n");
  CHECK(clipsTotal == 0, "cero muestras clip (>=0.999) en las 10 demos -> el master no clippea");
  CHECK(worstPeak < 1.0, ("pico maximo global < 1.0 (" + worstName + " a " +
      std::to_string(20 * std::log10(std::max(worstPeak, 1e-12))) + " dBFS)").c_str());
  // el salto maximo es INFORMATIVO: un barrido a 20 kHz lo sube legitimo. Un POP de
  // carga de preset es imposible aqui: el state entra ANTES de activate y no hay
  // eventos de param durante la escena (eso lo cubren eq_pop/toggles/host.cpp).
  printf("  (informativo) peor salto entre muestras: %.4f en %s\n", worstJump, worstJumpName.c_str());
  printf("\nprobe_demos: %s\n", fails ? "HAY FALLOS" : "TODO OK");
  return fails;
}
