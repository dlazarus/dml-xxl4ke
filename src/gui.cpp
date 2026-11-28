// ---------------------------------------------------------------------------
// GUI del "Apolo XXL 4k E" — frontal definitivo estilo PA.png (F4):
// paneles gris SSL sobre fondo casi negro, knobs "cabeza de gallina" con
// capuchon de color y puntero, escala serigrafiada 7h-12h-5h, botones
// balancin crema con LED, medidor GR de LEDs verde/naranja/rojo.
// Mecanismo X11 (ventana reparent, drag/rueda/doble clic, PNG offscreen)
// heredado del Bus-Comp/Neve, probado en REAPER 7.84.
// ---------------------------------------------------------------------------
#include "gui.h"
#include "layout.h"

#include <X11/Xlib.h>
#include <X11/Xutil.h>
#include <X11/Xatom.h>

#include <cairo/cairo.h>
#include <cairo/cairo-xlib.h>

#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <mutex>
#include <poll.h>
#include <string>
#include <thread>

#define EXPORT __attribute__((visibility("default")))

namespace {

void polar(double cx, double cy, double d, double angDeg, double *x, double *y) {
  double a = angDeg * M_PI / 180.0;
  *x = cx + d * std::sin(a);
  *y = cy - d * std::cos(a);
}

void txt(cairo_t *cr, double x, double y, const char *s, double size,
         bool center = true, double r = 1, double g = 1, double b = 1) {
  cairo_select_font_face(cr, "sans-serif", CAIRO_FONT_SLANT_NORMAL,
                         CAIRO_FONT_WEIGHT_NORMAL);
  cairo_set_font_size(cr, size);
  cairo_text_extents_t ext;
  cairo_text_extents(cr, s, &ext);
  double tx = center ? x - (ext.x_bearing + ext.width / 2.0) : x - ext.x_bearing;
  double ty = center ? y - (ext.y_bearing + ext.height / 2.0) : y - ext.y_bearing;
  cairo_set_source_rgb(cr, r, g, b);
  cairo_move_to(cr, tx, ty);
  cairo_show_text(cr, s);
}

void roundRect(cairo_t *cr, double x, double y, double w, double h, double rad) {
  cairo_new_sub_path(cr);
  cairo_arc(cr, x + w - rad, y + rad, rad, -M_PI / 2, 0);
  cairo_arc(cr, x + w - rad, y + h - rad, rad, 0, M_PI / 2);
  cairo_arc(cr, x + rad, y + h - rad, rad, M_PI / 2, M_PI);
  cairo_arc(cr, x + rad, y + rad, rad, M_PI, 3 * M_PI / 2);
  cairo_close_path(cr);
}

void drawScrew(cairo_t *cr, double x, double y, double r) {
  cairo_set_source_rgb(cr, 0.10, 0.10, 0.11);
  cairo_arc(cr, x, y, r, 0, 2 * M_PI);
  cairo_fill(cr);
  cairo_set_source_rgb(cr, 0.22, 0.22, 0.24);
  cairo_arc(cr, x, y, r * 0.72, 0, 2 * M_PI);
  cairo_fill(cr);
  cairo_set_line_width(cr, 1.4);
  cairo_set_source_rgb(cr, 0.05, 0.05, 0.06);
  double a = 0.6;
  cairo_move_to(cr, x - r * 0.55 * std::cos(a), y - r * 0.55 * std::sin(a));
  cairo_line_to(cr, x + r * 0.55 * std::cos(a), y + r * 0.55 * std::cos(a) * 0 + r * 0.55 * std::sin(a));
  cairo_stroke(cr);
}

// Paleta muestreada de docs/ref/PA.png (bx_console SSL 4000 E):
// rojo (185,35,38), verde (60,120,70), azul (64,140,185), crema (196,197,191),
// gris LF (92,95,98), panel (49,51,52). *ptr = color del puntero.
void knobRGB(int color, double *r, double *g, double *b, double *hi,
             double *pr, double *pg, double *pb) {
  switch (color) {
    case KC_RED:    *r=0.726; *g=0.137; *b=0.149; *hi=0.95;
                    *pr=0.95; *pg=0.95; *pb=0.94; break;
    case KC_GREEN:  *r=0.235; *g=0.471; *b=0.275; *hi=0.95;
                    *pr=0.95; *pg=0.95; *pb=0.94; break;
    case KC_BLUE:   *r=0.251; *g=0.549; *b=0.725; *hi=0.95;
                    *pr=0.95; *pg=0.95; *pb=0.94; break;
    case KC_GRAY:   *r=0.361; *g=0.373; *b=0.384; *hi=0.95;
                    *pr=0.95; *pg=0.95; *pb=0.94; break;
    default:        *r=0.769; *g=0.773; *b=0.749; *hi=1.02;   // crema SSL
                    *pr=0.08; *pg=0.08; *pb=0.09; break;      // puntero negro
  }
}

// knob SSL "cabeza de gallina": falda de flange metal + capuchon de color +
// puntero; escala numerada en los puntos min/arriba/max; nombre debajo (bx).
void drawKnob(cairo_t *cr, const KnobUI &k, double v) {
  double cx = k.cx, cy = k.cy, r = k.r;
  const ParamDef &d = PARAM_DEFS[k.param];
  double ang = knobAngleCont(v, d.min, d.max);

  // anillo de puntos SSL (13) de las 7h a las 5h pasando por arriba
  for (int i = 0; i <= 12; ++i) {
    double a = -150.0 + 300.0 * i / 12.0;
    double dx, dy;
    polar(cx, cy, r + 7, a, &dx, &dy);
    cairo_set_source_rgb(cr, 0.78, 0.78, 0.78);
    cairo_arc(cr, dx, dy, 1.0, 0, 2 * M_PI);
    cairo_fill(cr);
  }
  // etiquetas de escala: min/max junto a las 7h y 5h; centro arriba (0 dB)
  struct { const char *t; double a; } tick[3] = {
    { k.tLo, -150.0 }, { k.tTop, 0.0 }, { k.tHi, 150.0 }
  };
  for (auto &tk : tick) {
    if (!tk.t) continue;
    double dx, dy;
    polar(cx, cy, r + 13.0, tk.a, &dx, &dy);
    txt(cr, dx, dy, tk.t, 5.5, true, 0.72, 0.72, 0.72);
  }
  // nombre del mando, debajo (encaja en el hueco de las 7h-5h, estilo bx);
  // los knobs de frecuencia no llevan nombre: la banda se nombra en el GAIN
  if (k.label) txt(cr, cx, cy + r + 17.0, k.label, 6.2, true, 0.85, 0.85, 0.85);

  double cr_, cg, cb, chi, pR, pG, pB;
  knobRGB(k.color, &cr_, &cg, &cb, &chi, &pR, &pG, &pB);

  // sombra
  cairo_set_source_rgba(cr, 0, 0, 0, 0.55);
  cairo_arc(cr, cx, cy + 2.5, r + 2.5, 0, 2 * M_PI);
  cairo_fill(cr);
  // falda/flange metal gris (la "gallina") con surco del puntero
  cairo_pattern_t *sk = cairo_pattern_create_radial(cx - r * 0.3, cy - r * 0.4, r * 0.1,
                                                    cx, cy, r * 1.1);
  cairo_pattern_add_color_stop_rgb(sk, 0, 0.72, 0.72, 0.72);
  cairo_pattern_add_color_stop_rgb(sk, 0.7, 0.52, 0.52, 0.53);
  cairo_pattern_add_color_stop_rgb(sk, 1, 0.30, 0.30, 0.31);
  cairo_arc(cr, cx, cy, r, 0, 2 * M_PI);
  cairo_set_source(cr, sk);
  cairo_fill(cr);
  cairo_pattern_destroy(sk);
  // capuchon interior de color (0.78 r)
  double ir = r * 0.78;
  cairo_pattern_t *cap = cairo_pattern_create_radial(cx - ir * 0.35, cy - ir * 0.45, ir * 0.1,
                                                     cx, cy, ir * 1.2);
  cairo_pattern_add_color_stop_rgb(cap, 0, cr_ * chi + (1 - chi) * 0.30,
                                   cg * chi + (1 - chi) * 0.30, cb * chi + (1 - chi) * 0.32);
  cairo_pattern_add_color_stop_rgb(cap, 0.75, cr_, cg, cb);
  cairo_pattern_add_color_stop_rgb(cap, 1, cr_ * 0.55, cg * 0.55, cb * 0.55);
  cairo_arc(cr, cx, cy, ir, 0, 2 * M_PI);
  cairo_set_source(cr, cap);
  cairo_fill(cr);
  cairo_pattern_destroy(cap);
  // puntero del centro del capuchon al borde (largo, estilo SSL)
  double px, py;
  polar(cx, cy, r - 1, ang, &px, &py);
  double qx, qy;
  polar(cx, cy, ir * 0.15, ang + 180.0, &qx, &qy);
  cairo_set_line_width(cr, 2.2);
  cairo_set_line_cap(cr, CAIRO_LINE_CAP_ROUND);
  cairo_set_source_rgb(cr, pR, pG, pB);
  cairo_move_to(cr, qx, qy);
  cairo_line_to(cr, px, py);
  cairo_stroke(cr);
  cairo_set_line_cap(cr, CAIRO_LINE_CAP_BUTT);
}

// boton tipo balancin SSL (bx): rectangulo crema cuando ON / gris cuando OFF,
// texto dentro, LED de estado debajo (color opcional por parametro)
void drawButton(cairo_t *cr, const KnobUI &k, double v) {
  double cx = k.cx, cy = k.cy;
  const ParamDef &d = PARAM_DEFS[k.param];
  bool on = v > 0.5;
  int sel = (int)(v + 0.5);
  double w = 40.0, h = 20.0;
  // marco negro (zocalo)
  roundRect(cr, cx - w / 2 - 2, cy - h / 2 - 2, w + 4, h + 4, 3);
  cairo_set_source_rgb(cr, 0.05, 0.05, 0.055);
  cairo_fill(cr);
  // tecla
  roundRect(cr, cx - w / 2, cy - h / 2 + (on ? 1.2 : 0), w, h, 2.5);
  if (on || k.steps == 3) {
    if (k.steps == 3) {
      // selector de 3 (DYN TO): tecla crema solo si hay seleccion > 0 visible;
      // siempre crema con el valor dentro
      cairo_set_source_rgb(cr, 0.769, 0.773, 0.749);
    } else {
      cairo_set_source_rgb(cr, 0.769, 0.773, 0.749);   // crema PA.png
    }
  } else {
    cairo_set_source_rgb(cr, 0.40, 0.41, 0.42);        // OFF: gris apagado
  }
  cairo_fill(cr);
  // texto dentro de la tecla
  char buf[24];
  if (k.steps == 3) {
    // DYN_TO / triestado: usar el texto de param si cabe, si no letra
    const char *names3[3] = { "DYN", "E", "KEY" };
    const char *nm = names3[sel < 0 ? 0 : (sel > 2 ? 2 : sel)];
    if (k.param == P_DYN_TO) snprintf(buf, sizeof buf, "%s", nm);
    else snprintf(buf, sizeof buf, "%d", sel);
  } else if (k.param == P_EXP_MODE) {
    snprintf(buf, sizeof buf, "%s", on ? "EXP" : "GATE");
  } else {
    snprintf(buf, sizeof buf, "%s", k.label);
  }
  double fs = strlen(buf) > 5 ? 6.0 : (strlen(buf) > 3 ? 7.0 : 7.8);
  txt(cr, cx, cy + (on ? 0.6 : 0), buf, fs, true,
      on || k.steps == 3 ? 0.06 : 0.85, on || k.steps == 3 ? 0.06 : 0.85,
      on || k.steps == 3 ? 0.07 : 0.85);
  // LED de estado debajo
  double lx = cx, ly = cy + h / 2 + 7.5;
  bool led = (k.steps == 3) ? true : on;
  double lr = 0.30, lg2 = 0.75, lb = 0.30;           // verde SSL
  if (k.param == P_DYN_TO) {
    if (sel == 0) { lr = 0.20; lg2 = 0.80; lb = 0.25; }        // DYN: verde
    else if (sel == 1) { lr = 0.85; lg2 = 0.60; lb = 0.10; }   // E: ambar
    else { lr = 0.85; lg2 = 0.16; lb = 0.12; }                 // KEY: rojo
    led = true;
  }
  if (k.param == P_EXP_MODE && on) { lr = 0.85; lg2 = 0.60; lb = 0.10; }
  if (led) {
    cairo_pattern_t *gl = cairo_pattern_create_radial(lx, ly, 0.5, lx, ly, 6);
    cairo_pattern_add_color_stop_rgba(gl, 0, lr, lg2, lb, 0.85);
    cairo_pattern_add_color_stop_rgba(gl, 1, lr, lg2, lb, 0.0);
    cairo_arc(cr, lx, ly, 6, 0, 2 * M_PI);
    cairo_set_source(cr, gl);
    cairo_fill(cr);
    cairo_pattern_destroy(gl);
    cairo_set_source_rgb(cr, lr, lg2, lb);
  } else {
    cairo_set_source_rgb(cr, 0.16, 0.17, 0.16);
  }
  cairo_arc(cr, lx, ly, 2.2, 0, 2 * M_PI);
  cairo_fill(cr);
}

// medidor GR ("EXP dB" estilo bx): barra de 0..40 dB de reduccion, LED verde
// abajo, naranja y rojo al crecer. needle = grDb (0 = nada iluminado)
void drawMeter(cairo_t *cr, double x, double y, double w, double h, double db) {
  roundRect(cr, x, y, w, h, 3);
  cairo_set_source_rgb(cr, 0.05, 0.05, 0.055);
  cairo_fill(cr);
  int nled = 24;
  double lw = (w - 6) / nled;
  for (int i = 0; i < nled; ++i) {
    double lo = 40.0 * i / nled;          // GR dB que ilumina este segmento
    bool on = db >= lo;
    double t = (double)i / (nled - 1);
    if (on) {
      if (t > 0.87) cairo_set_source_rgb(cr, 0.86, 0.10, 0.08);   // rojo
      else if (t > 0.70) cairo_set_source_rgb(cr, 0.94, 0.33, 0.0); // naranja fuerte
      else if (t > 0.25) cairo_set_source_rgb(cr, 0.92, 0.45, 0.05);// naranja bx
      else cairo_set_source_rgb(cr, 0.18, 0.70, 0.25);             // verde baja
    } else {
      // segmentos "apagados" con hueco tenue (LED fisico sin alimentar)
      if (t > 0.70) cairo_set_source_rgb(cr, 0.26, 0.11, 0.05);
      else if (t > 0.25) cairo_set_source_rgb(cr, 0.22, 0.12, 0.05);
      else cairo_set_source_rgb(cr, 0.06, 0.16, 0.09);
    }
    cairo_rectangle(cr, x + 3 + i * lw + 0.6, y + 3, lw - 1.2, h - 6);
    cairo_fill(cr);
  }
}

}  // namespace

// ---------------------------------------------------------------------------
// Panel completo
// ---------------------------------------------------------------------------
void paint_ui(cairo_t *cr, const double v[P_NPARAMS], double needle) {
  // fondo casi negro (PA.png: (4,4,4)) y paneles gris SSL (49,51,52)
  cairo_set_source_rgb(cr, 0.016, 0.016, 0.016);
  cairo_rectangle(cr, 0, 0, UI_W, UI_H);
  cairo_fill(cr);
  for (int p = 0; p < 3; ++p) {
    cairo_pattern_t *bg = cairo_pattern_create_linear(0, 0, 0, UI_H);
    cairo_pattern_add_color_stop_rgb(bg, 0, 0.208, 0.216, 0.222);
    cairo_pattern_add_color_stop_rgb(bg, 0.5, 0.188, 0.196, 0.202);
    cairo_pattern_add_color_stop_rgb(bg, 1, 0.165, 0.172, 0.180);
    roundRect(cr, p * PANEL_W + 1.5, 1.5, PANEL_W - 3, UI_H - 3, PANEL_RAD);
    cairo_set_source(cr, bg);
    cairo_fill(cr);
    cairo_pattern_destroy(bg);
    roundRect(cr, p * PANEL_W + 2.1, 2.1, PANEL_W - 4.2, UI_H - 4.2, PANEL_RAD - 1);
    cairo_set_line_width(cr, 1.0);
    cairo_set_source_rgba(cr, 1, 1, 1, 0.07);
    cairo_stroke(cr);
  }

  // tornillos en las esquinas
  drawScrew(cr, 14, 14, 6);
  drawScrew(cr, UI_W - 14, 14, 6);
  drawScrew(cr, 14, UI_H - 14, 6);
  drawScrew(cr, UI_W - 14, UI_H - 14, 6);

  // cabeceras de sección
  txt(cr, PANEL_W / 2, 22, "FILTERS \u00b7 DYNAMICS", 9.5, true, 0.88, 0.88, 0.88);
  txt(cr, PANEL_W + PANEL_W / 2, 22, "EQUALISER 242", 10.0, true, 0.88, 0.88, 0.88);
  for (int p = 0; p < 2; ++p) {                 // filete fino bajo la cabecera
    cairo_set_line_width(cr, 1.0);
    cairo_set_source_rgba(cr, 1, 1, 1, 0.28);
    cairo_move_to(cr, p * PANEL_W + 10, 33.5);
    cairo_line_to(cr, (p + 1) * PANEL_W - 10, 33.5);
    cairo_stroke(cr);
  }

  // logo panel 3: "APOLO" (clic = OS x4, halo rojo si activo) + "XXL 4k E"
  if (v[P_OS] > 0.5) {
    cairo_pattern_t *gl = cairo_pattern_create_radial(LOGO_X, LOGO_Y, 3,
                                                      LOGO_X, LOGO_Y, 28);
    cairo_pattern_add_color_stop_rgba(gl, 0.0, 1.0, 0.15, 0.08, 0.45);
    cairo_pattern_add_color_stop_rgba(gl, 1.0, 1.0, 0.15, 0.08, 0.0);
    cairo_set_source(cr, gl);
    cairo_rectangle(cr, LOGO_X - 40, LOGO_Y - 22, 80, 44);
    cairo_fill(cr);
    cairo_pattern_destroy(gl);
    txt(cr, LOGO_X, LOGO_Y, "APOLO", 14, true, 0.98, 0.16, 0.10);
  } else {
    txt(cr, LOGO_X, LOGO_Y, "APOLO", 14, true, 0.95, 0.95, 0.95);
  }
  txt(cr, LOGO_X, LOGO_Y + 16, "XXL 4k E", 11, true, 0.9, 0.9, 0.9);
  txt(cr, LOGO_X, 78, "OUTPUT", 9.5, true, 0.85, 0.85, 0.85);

  // medidor provisional (panel 3) + OVL
  drawMeter(cr, 2 * PANEL_W + 14, 92, PANEL_W - 28, 16, needle);
  txt(cr, 2 * PANEL_W + 22, 120, "OVL", 7.0, true, v[P_POWER] > 0.5 ? 0.8 : 0.35,
      v[P_POWER] > 0.5 ? 0.25 : 0.35, v[P_POWER] > 0.5 ? 0.20 : 0.35);
  txt(cr, 2 * PANEL_W + PANEL_W / 2, 120, "GAIN REDUCTION  dB", 6.4, true, 0.7, 0.7, 0.7);

  txt(cr, PANEL_W / 2, UI_H - 18, "A P O L O   X X L   4 k   E", 7.2, true,
      0.55, 0.55, 0.55);

  // mandos: perillas continuas y balances/botones steppers (estilo bx)
  for (int i = 0; i < N_KNOBS; ++i) {
    if (KNOBS[i].steps >= 2) drawButton(cr, KNOBS[i], v[KNOBS[i].param]);
    else drawKnob(cr, KNOBS[i], v[KNOBS[i].param]);
  }
}

// ---------------------------------------------------------------------------
// Editor X11 (mecanismo idéntico al del Bus-Comp, probado en REAPER 7.84)
// ---------------------------------------------------------------------------
struct Editor::Impl {
  UiSink *sink = nullptr;
  bool floating = false;
  Display *dpy = nullptr;
  int scr = 0;
  Window win = 0;
  Atom atomRedraw = 0, atomDelete = 0;
  cairo_surface_t *surf = nullptr, *buf = nullptr;
  std::atomic<bool> running{false};
  std::atomic<bool> needPaint{false};
  std::thread th;

  int dragKnob = -1;
  double dragStartY = 0, dragStartV = 0, dragStep = 22;
  int lastPressKnob = -1;
  unsigned long lastPressMs = 0;

  double val(int id) { return sink->value(id); }
  void setVal(int id, double v) {
    const ParamDef &d = PARAM_DEFS[id];
    if (d.stepped) {
      v = std::floor(v + 0.5);
      if (v < d.min) v = d.min;
      if (v > d.max) v = d.max;
    } else {
      if (v < d.min) v = d.min;
      if (v > d.max) v = d.max;
    }
    if (v == val(id)) return;
    sink->setValueFromGui(id, v);
  }

  unsigned long lastDbgPaint = 0, lastDbgNeedle = 0;

  unsigned long nowMs() {
    return (unsigned long)(std::chrono::duration_cast<std::chrono::milliseconds>(
                             std::chrono::steady_clock::now().time_since_epoch())
                             .count());
  }

  // Teclas balancín/triestado (steps >= 2): se dibujan como rectángulo 40x20 +
  // zócalo + LED debajo -> el área de clic es rectangular, no circular.
  int hitButton(double x, double y) {
    for (int i = 0; i < N_KNOBS; ++i) {
      if (KNOBS[i].steps < 2) continue;
      double w = 46.0, h = 28.0;      // tecla + zócalo + LED bajo la tecla
      if (std::fabs(x - KNOBS[i].cx) <= w / 2 &&
          std::fabs(y - (KNOBS[i].cy + 3.5)) <= h / 2) return i;
    }
    return -1;
  }

  int hitKnob(double x, double y) {
    for (int i = 0; i < N_KNOBS; ++i) {
      if (KNOBS[i].steps >= 2) continue;      // las teclas van por hitButton
      double dx = x - KNOBS[i].cx, dy = y - KNOBS[i].cy;
      double rr = KNOBS[i].r + 14;
      if (dx * dx + dy * dy <= rr * rr) return i;
    }
    return -1;
  }

  void paint() {
    if (!surf || !buf) return;
    if (getenv("XXL_DEBUG")) {
      unsigned long t = nowMs();
      if (t - lastDbgPaint > 400) {
        lastDbgPaint = t;
        fprintf(stderr, "[xxl] paint this=%p sink=%p dynIn=%.3g cmpIn=%.3g thr=%.3g\n",
                (void *)this, (void *)sink, val(P_DYN_IN), val(P_CMP_IN), val(P_CMP_THR));
      }
    }
    double v[P_NPARAMS];
    for (int i = 0; i < P_NPARAMS; ++i) v[i] = val(i);
    double nd = sink->needle();
    XLockDisplay(dpy);
    cairo_t *cb = cairo_create(buf);
    cairo_scale(cb, UI_SCALE, UI_SCALE);
    paint_ui(cb, v, nd);
    cairo_destroy(cb);
    cairo_surface_flush(buf);
    cairo_t *cw = cairo_create(surf);
    cairo_set_source_surface(cw, buf, 0, 0);
    cairo_paint(cw);
    cairo_destroy(cw);
    cairo_surface_flush(surf);
    XFlush(dpy);
    XUnlockDisplay(dpy);
  }

  void onButton(double x, double y, int button, bool press) {
    x /= UI_SCALE;
    y /= UI_SCALE;
    if (button == 4 || button == 5) {
      if (!press) return;
      int k = hitKnob(x, y);
      if (k < 0) k = hitButton(x, y);
      if (k < 0) return;
      int pid = KNOBS[k].param;
      const ParamDef &d = PARAM_DEFS[pid];
      double dir = button == 4 ? 1.0 : -1.0;
      if (d.stepped) setVal(pid, val(pid) + dir);      // setVal cierra en min/max
      else setVal(pid, val(pid) + dir * (d.max - d.min) * 0.01);
      paint();
      return;
    }
    if (button != 1) return;
    // CLIC EN TECLA: balancín de 2 = conmutar; triestado (DYN TO) = rotar
    // DYN -> E -> KEY. Sin esto, un clic en una tecla no hacía nada (solo
    // arrastrar la cambiaba) -- defecto encontrado en REAPER (F5).
    if (press) {
      int b = hitButton(x, y);
      if (b >= 0) {
        int pid = KNOBS[b].param;
        const ParamDef &d = PARAM_DEFS[pid];
        double nv;
        if (d.max - d.min > 1.5) {                     // triestado
          int sel = (int)(val(pid) + 0.5) + 1;
          int span = (int)(d.max - d.min) + 1;
          nv = d.min + (double)(sel % span);
        } else {
          nv = val(pid) > (d.min + d.max) / 2 ? d.min : d.max;
        }
        setVal(pid, nv);
        paint();
        return;
      }
    }
    if (press) {
      // toggle OS: la palabra "APOLO" del logo (panel 3)
      if (std::fabs(x - LOGO_X) < LOGO_HW && std::fabs(y - LOGO_Y) < LOGO_HH) {
        setVal(P_OS, val(P_OS) > 0.5 ? 0 : 1);
        paint();
        return;
      }
      int k = hitKnob(x, y);
      if (k >= 0) {
        unsigned long t = nowMs();
        if (k == lastPressKnob && t - lastPressMs < 350) {
          setVal(KNOBS[k].param, PARAM_DEFS[KNOBS[k].param].def);
          lastPressKnob = -1;
          paint();
          return;
        }
        lastPressKnob = k;
        lastPressMs = t;
        dragKnob = k;
        const ParamDef &pd = PARAM_DEFS[KNOBS[k].param];
        dragStep = pd.stepped ? 12.0 : 2.0;
        dragStartY = y;
        dragStartV = val(KNOBS[k].param);
      }
    } else {
      dragKnob = -1;
    }
  }

  void onMotion(double x, double y) {
    x /= UI_SCALE;
    y /= UI_SCALE;
    if (dragKnob < 0) return;
    int pid = KNOBS[dragKnob].param;
    const ParamDef &d = PARAM_DEFS[pid];
    double dy = dragStartY - y;
    if (d.stepped) setVal(pid, dragStartV + std::lround(dy / dragStep));
    else setVal(pid, dragStartV + dy * (d.max - d.min) * 0.005);
    needPaint = true;
  }

  void loop() {
    pollfd pf;
    pf.fd = ConnectionNumber(dpy);
    pf.events = POLLIN;
    double lastNeedle = -1e9;
    unsigned long lastPaint = 0;
    while (running.load()) {
      if (getenv("XXL_DEBUG")) {
        unsigned long t0 = nowMs();
        if (t0 - lastDbgNeedle > 700) {
          lastDbgNeedle = t0;
          fprintf(stderr, "[xxl] needle=%.3g running=%d\n", sink->needle(), 1);
        }
      }
      int pr = poll(&pf, 1, 40);
      (void)pr;
      XLockDisplay(dpy);
      while (XPending(dpy)) {
        XEvent ev;
        XNextEvent(dpy, &ev);
        XUnlockDisplay(dpy);
        bool repaint = false;
        switch (ev.type) {
          case Expose:
            if (ev.xexpose.window == win && ev.xexpose.count == 0) repaint = true;
            break;
          case ClientMessage:
            if (ev.xclient.window == win) {
              if ((Atom)ev.xclient.data.l[0] == atomRedraw) repaint = true;
              else if ((Atom)ev.xclient.data.l[0] == atomDelete) running = false;
            }
            break;
          case ButtonPress:
            if (ev.xbutton.window == win) onButton(ev.xbutton.x, ev.xbutton.y, ev.xbutton.button, true);
            break;
          case ButtonRelease:
            if (ev.xbutton.window == win) onButton(ev.xbutton.x, ev.xbutton.y, ev.xbutton.button, false);
            break;
          case MotionNotify:
            if (ev.xmotion.window == win) {
              while (XPending(dpy)) {
                XEvent peek;
                XPeekEvent(dpy, &peek);
                if (peek.type != MotionNotify || peek.xmotion.window != win) break;
                XNextEvent(dpy, &ev);
              }
              onMotion(ev.xmotion.x, ev.xmotion.y);
            }
            break;
          case ConfigureNotify:
            repaint = true;
            break;
          default: break;
        }
        if (repaint) paint();
        XLockDisplay(dpy);
      }
      XUnlockDisplay(dpy);
      if (needPaint) { needPaint = false; paint(); continue; }
      double nd = sink->needle();
      unsigned long t = nowMs();
      if (std::fabs(nd - lastNeedle) > 0.02 && t - lastPaint > 38) {
        paint();
        lastPaint = t;
        lastNeedle = nd;
      }
    }
  }
};

Editor *Editor::create(UiSink *sink, bool floating) {
  static std::once_flag itOnce;
  std::call_once(itOnce, [] { XInitThreads(); });

  Display *dpy = XOpenDisplay(nullptr);
  if (!dpy) return nullptr;

  Impl *im = new Impl();
  im->sink = sink;
  im->floating = floating;
  im->dpy = dpy;
  im->scr = DefaultScreen(dpy);

  im->atomRedraw = XInternAtom(dpy, "APOLO_REDRAW", False);
  im->atomDelete = XInternAtom(dpy, "WM_DELETE_WINDOW", False);

  XSetWindowAttributes at = {};
  XColor bgc = {};
  bgc.red = 0x24 * 257; bgc.green = 0x25 * 257; bgc.blue = 0x27 * 257;
  XAllocColor(dpy, DefaultColormap(dpy, im->scr), &bgc);
  at.background_pixel = bgc.pixel;
  at.event_mask = ExposureMask | ButtonPressMask | ButtonReleaseMask |
                  PointerMotionMask | StructureNotifyMask | FocusChangeMask;
  Window w = XCreateWindow(dpy, RootWindow(dpy, im->scr), 0, 0, WIN_W, WIN_H, 0,
                           DefaultDepth(dpy, im->scr), InputOutput,
                           DefaultVisual(dpy, im->scr),
                           CWBackPixel | CWEventMask, &at);
  im->win = w;

  if (floating) {
    XStoreName(dpy, w, "Apolo XXL 4k E");
    XSetWMProtocols(dpy, w, &im->atomDelete, 1);
  } else {
    Atom ei = XInternAtom(dpy, "_XEMBED_INFO", False);
    long info[2] = {0, 0};
    XChangeProperty(dpy, w, ei, ei, 32, PropModeReplace, (unsigned char *)info, 2);
    XSizeHints sh = {};
    sh.flags = PMinSize | PMaxSize;
    sh.min_width = sh.max_width = WIN_W;
    sh.min_height = sh.max_height = WIN_H;
    XSetWMNormalHints(dpy, w, &sh);
  }

  im->surf = cairo_xlib_surface_create(dpy, w, DefaultVisual(dpy, im->scr), WIN_W, WIN_H);
  im->buf = cairo_image_surface_create(CAIRO_FORMAT_RGB24, WIN_W, WIN_H);

  im->running = true;
  im->th = std::thread([im] { im->loop(); });

  return new Editor(im);
}

void Editor::destroy() {
  Impl *im = impl;
  if (!im) return;
  im->running = false;
  if (im->th.joinable()) im->th.join();
  if (im->buf) cairo_surface_destroy(im->buf);
  if (im->surf) cairo_surface_destroy(im->surf);
  if (im->win) XDestroyWindow(im->dpy, im->win);
  if (im->dpy) XCloseDisplay(im->dpy);
  delete im;
  delete this;
}

bool Editor::setParent(unsigned long xid) {
  XLockDisplay(impl->dpy);
  XReparentWindow(impl->dpy, impl->win, (Window)xid, 0, 0);
  XFlush(impl->dpy);
  XUnlockDisplay(impl->dpy);
  wake();
  return true;
}

void Editor::setTransient(unsigned long xid) {
  XLockDisplay(impl->dpy);
  Window w = (Window)xid;
  Atom a = XInternAtom(impl->dpy, "WM_TRANSIENT_FOR", False);
  XChangeProperty(impl->dpy, impl->win, a, XA_WINDOW, 32, PropModeReplace,
                  (unsigned char *)&w, 1);
  XUnlockDisplay(impl->dpy);
}

void Editor::show() {
  XLockDisplay(impl->dpy);
  XMapRaised(impl->dpy, impl->win);
  XFlush(impl->dpy);
  XUnlockDisplay(impl->dpy);
  wake();
}

void Editor::hide() {
  XLockDisplay(impl->dpy);
  XUnmapWindow(impl->dpy, impl->win);
  XFlush(impl->dpy);
  XUnlockDisplay(impl->dpy);
}

void Editor::wake() {
  if (!impl || !impl->dpy) return;
  XLockDisplay(impl->dpy);
  XEvent ev = {};
  ev.xclient.type = ClientMessage;
  ev.xclient.window = impl->win;
  ev.xclient.message_type = impl->atomRedraw;
  ev.xclient.format = 32;
  ev.xclient.data.l[0] = (long)impl->atomRedraw;
  XSendEvent(impl->dpy, impl->win, False, 0, &ev);
  XUnlockDisplay(impl->dpy);
}

// render offscreen para el mini-host / tests
extern "C" EXPORT int apolo_xxl4ke_render_png(const char *path, const double *v,
                                              double needle) {
  double dv[P_NPARAMS];
  if (v) memcpy(dv, v, sizeof dv);
  else for (int i = 0; i < P_NPARAMS; ++i) dv[i] = PARAM_DEFS[i].def;
  cairo_surface_t *s = cairo_image_surface_create(CAIRO_FORMAT_RGB24, WIN_W, WIN_H);
  cairo_t *cr = cairo_create(s);
  cairo_scale(cr, UI_SCALE, UI_SCALE);
  paint_ui(cr, dv, needle);
  int st = cairo_surface_write_to_png(s, path);
  cairo_destroy(cr);
  cairo_surface_destroy(s);
  return st == CAIRO_STATUS_SUCCESS ? 0 : 1;
}
