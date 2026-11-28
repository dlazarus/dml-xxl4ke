// ---------------------------------------------------------------------------
// GUI del "Apolo XXL 4k E" — F0: frontal provisional (rejilla de mandos sobre
// 3 paneles grafito) con el mecanismo X11 probado del Bus-Comp/Neve: ventana
// propia reparent, drag/rueda/doble clic, render offscreen a PNG.
// F4 sustituirá paint_ui() por el frontal definitivo estilo PA.png.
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

void knobRGB(int color, double *r, double *g, double *b, double *hi) {
  switch (color) {
    case KC_RED:    *r = 0.62; *g = 0.13; *b = 0.11; *hi = 0.85; break;
    case KC_GREEN:  *r = 0.13; *g = 0.45; *b = 0.24; *hi = 0.80; break;
    case KC_BLUE:   *r = 0.15; *g = 0.30; *b = 0.62; *hi = 0.80; break;
    case KC_BLACK:  *r = 0.09; *g = 0.09; *b = 0.10; *hi = 0.45; break;
    case KC_WHITE:  *r = 0.80; *g = 0.80; *b = 0.82; *hi = 1.00; break;
    default:        *r = 0.42; *g = 0.45; *b = 0.49; *hi = 0.85; break;  // gris
  }
}

// knob generico: falda con puntos, cuerpo con color, puntero blanco
void drawKnob(cairo_t *cr, const KnobUI &k, double v) {
  double cx = k.cx, cy = k.cy, r = k.r;
  const ParamDef &d = PARAM_DEFS[k.param];
  double ang = knobAngleCont(v, d.min, d.max);

  // anillo de puntos (16) por la parte inferior
  for (int i = 0; i <= 16; ++i) {
    double a = 60.0 + 240.0 * i / 16.0;
    double dx, dy;
    polar(cx, cy, r + 6, a, &dx, &dy);
    cairo_set_source_rgb(cr, 0.80, 0.80, 0.80);
    cairo_arc(cr, dx, dy, 1.0, 0, 2 * M_PI);
    cairo_fill(cr);
  }
  // etiqueta encima
  txt(cr, cx, cy - r - 14, k.label, 7.5, true, 0.88, 0.88, 0.88);

  // sombra + cuerpo
  cairo_set_source_rgba(cr, 0, 0, 0, 0.5);
  cairo_arc(cr, cx, cy + 2, r + 3, 0, 2 * M_PI);
  cairo_fill(cr);
  double cr_, cg, cb, chi;
  knobRGB(k.color, &cr_, &cg, &cb, &chi);
  cairo_pattern_t *body = cairo_pattern_create_radial(cx - r * 0.35, cy - r * 0.45, r * 0.1,
                                                      cx, cy, r * 1.15);
  cairo_pattern_add_color_stop_rgb(body, 0, cr_ * chi + (1 - chi) * 0.25,
                                   cg * chi + (1 - chi) * 0.25, cb * chi + (1 - chi) * 0.27);
  cairo_pattern_add_color_stop_rgb(body, 0.65, cr_, cg, cb);
  cairo_pattern_add_color_stop_rgb(body, 1, cr_ * 0.45, cg * 0.45, cb * 0.45);
  cairo_arc(cr, cx, cy, r, 0, 2 * M_PI);
  cairo_set_source(cr, body);
  cairo_fill(cr);
  cairo_pattern_destroy(body);
  cairo_set_line_width(cr, 1.2);
  cairo_set_source_rgba(cr, 1, 1, 1, 0.25);
  cairo_arc(cr, cx, cy, r, 0, 2 * M_PI);
  cairo_stroke(cr);
  // puntero blanco
  double px, py;
  polar(cx, cy, r - 1, ang, &px, &py);
  cairo_set_line_width(cr, 2.6);
  cairo_set_source_rgb(cr, 0.97, 0.97, 0.97);
  cairo_move_to(cr, cx, cy);
  cairo_line_to(cr, px, py);
  cairo_stroke(cr);
}

// medidor LED horizontal provisional (panel 3): -24..+24 dBu
void drawMeter(cairo_t *cr, double x, double y, double w, double h, double db) {
  roundRect(cr, x, y, w, h, 3);
  cairo_set_source_rgb(cr, 0.05, 0.05, 0.055);
  cairo_fill(cr);
  int nled = 24;
  double lw = (w - 6) / nled;
  for (int i = 0; i < nled; ++i) {
    double lo = -24.0 + 48.0 * i / nled;
    bool on = db >= lo;
    double t = (double)i / (nled - 1);
    if (on) {
      if (t > 0.83) cairo_set_source_rgb(cr, 0.95, 0.20, 0.12);
      else if (t > 0.66) cairo_set_source_rgb(cr, 0.95, 0.80, 0.15);
      else cairo_set_source_rgb(cr, 0.20, 0.85, 0.30);
    } else {
      cairo_set_source_rgb(cr, 0.12, 0.13, 0.12);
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
  // grafito cepillado oscuro
  cairo_pattern_t *bg = cairo_pattern_create_linear(0, 0, 0, UI_H);
  cairo_pattern_add_color_stop_rgb(bg, 0, 0.20, 0.205, 0.215);
  cairo_pattern_add_color_stop_rgb(bg, 0.5, 0.175, 0.18, 0.19);
  cairo_pattern_add_color_stop_rgb(bg, 1, 0.14, 0.145, 0.155);
  roundRect(cr, 0, 0, UI_W, UI_H, PANEL_RAD);
  cairo_set_source(cr, bg);
  cairo_fill(cr);
  cairo_pattern_destroy(bg);

  roundRect(cr, 1.2, 1.2, UI_W - 2.4, UI_H - 2.4, PANEL_RAD - 1);
  cairo_set_line_width(cr, 1.0);
  cairo_set_source_rgba(cr, 1, 1, 1, 0.10);
  cairo_stroke(cr);

  // divisiones de los 3 paneles
  for (int p = 1; p < 3; ++p) {
    cairo_set_line_width(cr, 1.0);
    cairo_set_source_rgba(cr, 0, 0, 0, 0.6);
    cairo_move_to(cr, p * PANEL_W, 10);
    cairo_line_to(cr, p * PANEL_W, UI_H - 10);
    cairo_stroke(cr);
    cairo_set_source_rgba(cr, 1, 1, 1, 0.07);
    cairo_move_to(cr, p * PANEL_W + 1, 10);
    cairo_line_to(cr, p * PANEL_W + 1, UI_H - 10);
    cairo_stroke(cr);
  }

  // tornillos en las esquinas
  drawScrew(cr, 14, 14, 6);
  drawScrew(cr, UI_W - 14, 14, 6);
  drawScrew(cr, 14, UI_H - 14, 6);
  drawScrew(cr, UI_W - 14, UI_H - 14, 6);

  // cabeceras de sección
  txt(cr, PANEL_W / 2, 22, "INPUT · FILTERS · DYNAMICS", 9.5, true, 0.85, 0.85, 0.85);
  txt(cr, PANEL_W + PANEL_W / 2, 22, "EQUALISER 242", 10.5, true, 0.85, 0.85, 0.85);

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
  txt(cr, 2 * PANEL_W + 20, 118, "OVL", 7.5, true, v[P_POWER] > 0.5 ? 0.8 : 0.35,
      v[P_POWER] > 0.5 ? 0.25 : 0.35, v[P_POWER] > 0.5 ? 0.20 : 0.35);

  // mandos
  for (int i = 0; i < N_KNOBS; ++i) drawKnob(cr, KNOBS[i], v[KNOBS[i].param]);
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

  unsigned long nowMs() {
    return (unsigned long)(std::chrono::duration_cast<std::chrono::milliseconds>(
                             std::chrono::steady_clock::now().time_since_epoch())
                             .count());
  }

  int hitKnob(double x, double y) {
    for (int i = 0; i < N_KNOBS; ++i) {
      double dx = x - KNOBS[i].cx, dy = y - KNOBS[i].cy;
      double rr = KNOBS[i].r + 14;
      if (dx * dx + dy * dy <= rr * rr) return i;
    }
    return -1;
  }

  void paint() {
    if (!surf || !buf) return;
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
      if (k < 0) return;
      int pid = KNOBS[k].param;
      const ParamDef &d = PARAM_DEFS[pid];
      double dir = button == 4 ? 1.0 : -1.0;
      if (d.stepped) setVal(pid, val(pid) + dir);
      else setVal(pid, val(pid) + dir * (d.max - d.min) * 0.01);
      paint();
      return;
    }
    if (button != 1) return;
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
