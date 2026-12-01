// ---------------------------------------------------------------------------
// GUI del "Apolo XXL 4k E" — frontal estilo consola SSL 4000 E (docs/ref/PA.png,
// uad.webp, waves.png): paneles gris SSL, knobs "cabeza de gallina" con capuchon
// de color, DIAL NUMERADO en la falda (varios numeros por eje), teclas balancin
// con LED, lineas blancas de separacion de secciones y MEDIDOR DOBLE de LEDs
// (COMP | GATE, escala 20/14/10/6/3 del 82E10).
// Mecanismo X11 (ventana reparent, drag/rueda/doble clic, PNG offscreen)
// heredado del Bus-Comp/Neve, probado en REAPER 7.84.
// ---------------------------------------------------------------------------
#include "gui.h"
#include "layout.h"
#include "dsp.h"      // driveOs(): la luz del logo refleja el OS REAL (A/B XXL_DRIVE_OS)

#include <X11/Xlib.h>
#include <X11/Xutil.h>
#include <X11/Xatom.h>

#include <cairo/cairo.h>
#include <cairo/cairo-xlib.h>

#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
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

// txt con ancla horizontal: align 0 = centrado; +1 = el texto arranca en x (izquierda
// del texto en x); -1 = el texto termina en x (derecha del texto en x). Vertical siempre
// centrado en y.  (F6.2 paso 4: los numeros van AL LADO de su punto, como en UAD.)
void txtA(cairo_t *cr, double x, double y, const char *s, double size, int align,
          double r, double g, double b) {
  cairo_select_font_face(cr, "sans-serif", CAIRO_FONT_SLANT_NORMAL,
                         CAIRO_FONT_WEIGHT_NORMAL);
  cairo_set_font_size(cr, size);
  cairo_text_extents_t ext;
  cairo_text_extents(cr, s, &ext);
  double tx = x;
  if (align == 0)      tx = x - (ext.x_bearing + ext.width / 2.0);
  else if (align > 0)  tx = x - ext.x_bearing;
  else                 tx = x - (ext.x_bearing + ext.width);
  double ty = y - (ext.y_bearing + ext.height / 2.0);
  cairo_set_source_rgb(cr, r, g, b);
  cairo_move_to(cr, tx, ty);
  cairo_show_text(cr, s);
}

// txt con ALPHA (txt() solo pinta rgb).  Misma ancoración centrada.
void txtRGBA(cairo_t *cr, double x, double y, const char *s, double size,
             double r, double g, double b, double a) {
  cairo_select_font_face(cr, "sans-serif", CAIRO_FONT_SLANT_NORMAL,
                         CAIRO_FONT_WEIGHT_NORMAL);
  cairo_set_font_size(cr, size);
  cairo_text_extents_t ext;
  cairo_text_extents(cr, s, &ext);
  double tx = x - (ext.x_bearing + ext.width / 2.0);
  double ty = y - (ext.y_bearing + ext.height / 2.0);
  cairo_set_source_rgba(cr, r, g, b, a);
  cairo_move_to(cr, tx, ty);
  cairo_show_text(cr, s);
}

// Texto «encendido» (el logo rojo del oversampling): ocho copias del glifo desplazadas
// ~1 px con poca alpha + el texto encima — el borde difuso que lo hace ver luminoso.
// OJO: se HACE con copias y NO con cairo_stroke sobre el camino del texto: trazar glifos
// cambia la tolerancia del rasterizador de cairo y alguna linea fina posterior de 1 px
// (la regla del «INPUT») se pinta ~3/255 mas arriba.  Invisible, pero test/probe_logo.py
// compara el frontal encendido contra el apagado y eso lo detecta.
void txtLit(cairo_t *cr, double x, double y, const char *s, double size,
            double r, double g, double b, double glowA = 0.30, double spread = 1.05) {
  for (int i = 0; i < 8; ++i) {
    double a = i * (M_PI / 4.0);
    txtRGBA(cr, x + spread * std::cos(a), y + spread * std::sin(a), s, size, r, g, b, glowA);
  }
  txtRGBA(cr, x, y, s, size, r, g, b, 1.0);
}

// El «8 tumbado» (∞ = U+221E) de la falda del RATIO.  La API toy de cairo selecciona una
// sola fuente y NO hace fallback de glifos: en este equipo «sans-serif» resuelve Noto
// Sans, que no trae U+221E, y el numero salia como un toldo (□).  Para no depender de la
// fuente que haya en la maquina del usuario, el glifo se DIBUJA a mano: dos aros unidos,
// con la misma ancora, tamano y color que txtA().
static bool isInfGlyph(const char *s) {
  return s && (unsigned char)s[0] == 0xE2 && (unsigned char)s[1] == 0x88 &&
         (unsigned char)s[2] == 0x9E && s[3] == 0;
}
void txtInf(cairo_t *cr, double x, double y, double size, int align,
            double r, double g, double b) {
  double rad = size * 0.155;                 // radio de cada aro (tamaño ~ el de un digito)
  double w = 4.0 * rad;                      // ancho total del glifo
  double tx = x;
  if (align == 0)      tx = x - w / 2.0;
  else if (align > 0)  tx = x;
  else                 tx = x - w;
  cairo_set_source_rgb(cr, r, g, b);
  cairo_set_line_width(cr, size * 0.135);
  cairo_new_path(cr);
  cairo_new_sub_path(cr); cairo_arc(cr, tx + rad, y, rad, 0.0, 2.0 * M_PI);
  cairo_new_sub_path(cr); cairo_arc(cr, tx + 3.0 * rad, y, rad, 0.0, 2.0 * M_PI);
  cairo_stroke(cr);
}
// Numero de falda: texto normal o «∞» dibujado
void txtTick(cairo_t *cr, double x, double y, const char *s, double size, int align,
             double r, double g, double b) {
  if (isInfGlyph(s)) txtInf(cr, x, y, size, align, r, g, b);
  else               txtA(cr, x, y, s, size, align, r, g, b);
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
  cairo_line_to(cr, x + r * 0.55 * std::cos(a), y + r * 0.55 * std::sin(a));
  cairo_stroke(cr);
}

// Serigrafia de seccion: titulo alineado a la izquierda + filete blanco (las
// lineas blancas que separan las secciones en los frontales de referencia).
void sectionHeader(cairo_t *cr, double panelX, const char *title, double y,
                   double size = 9.0) {
  txt(cr, panelX + 10, y, title, size, false, 0.88, 0.88, 0.88);
  cairo_set_line_width(cr, 1.0);
  cairo_set_source_rgba(cr, 1, 1, 1, 0.42);
  cairo_move_to(cr, panelX + 9, y + 8.5);
  cairo_line_to(cr, panelX + PANEL_W - 9, y + 8.5);
  cairo_stroke(cr);
}

void hline(cairo_t *cr, double x0, double x1, double y, double alpha = 0.38) {
  cairo_set_line_width(cr, 1.0);
  cairo_set_source_rgba(cr, 1, 1, 1, alpha);
  cairo_move_to(cr, x0, y);
  cairo_line_to(cr, x1, y);
  cairo_stroke(cr);
}

// Paleta muestreada de docs/ref/PA.png (bx_console SSL 4000 E):
// rojo (185,35,38), verde (60,120,70), azul (64,140,185), crema (196,197,191),
// gris LF (92,95,98), marron LF original (150,90,45), panel (49,51,52).
void knobRGB(int color, double *r, double *g, double *b, double *hi,
             double *pr, double *pg, double *pb) {
  switch (color) {
    case KC_RED:    *r=0.726; *g=0.137; *b=0.149; *hi=0.95;
                    *pr=0.95; *pg=0.95; *pb=0.94; break;
    case KC_GREEN:  *r=0.235; *g=0.471; *b=0.275; *hi=0.95;
                    *pr=0.95; *pg=0.95; *pb=0.94; break;
    case KC_BLUE:   *r=0.251; *g=0.549; *b=0.725; *hi=0.95;
                    *pr=0.95; *pg=0.95; *pb=0.94; break;
    case KC_GRAY:   *r=0.165; *g=0.170; *b=0.175; *hi=0.95;   // F6.2 paso 8 (2-dic, titular:
                    *pr=0.95; *pg=0.95; *pb=0.94; break;       // "muy grises, mas oscuras"): de
                                                                // (92,95,98) a carbon ~RGBA(42,
                                                                // 43,45); el '242 real lleva la
                                                                // perilla de LF NEGRA
    case KC_BROWN:  *r=0.588; *g=0.353; *b=0.176; *hi=0.95;
                    *pr=0.95; *pg=0.95; *pb=0.94; break;
    default:        *r=0.769; *g=0.773; *b=0.749; *hi=1.02;   // crema SSL
                    *pr=0.08; *pg=0.08; *pb=0.09; break;      // puntero negro
  }
}

// knob SSL "cabeza de gallina": falda de flange metal + capuchon de color +
// puntero largo. DIAL: anillo de puntos + serigrafia numerada (DialTick) en las
// posiciones normalizadas del recorrido del eje.
void drawKnob(cairo_t *cr, const KnobUI &k, double v) {
  double cx = k.cx, cy = k.cy, r = k.r;

  // anillo de puntos SSL (11) de las 7h a las 5h pasando por arriba (F6.2 paso 4:
  // 30-nov, medido pixel a pixel sobre docs/ref/uad.webp: 11 puntos exactos de -150°
  // a +150° cada 30°; antes eran 13 cada 25°).  Gordos: Ø ~2.7 (en la ref el punto
  // mide ~0.2r del knob; aquí r=12 => ~1.2-1.35 por petición del titular "gordotes").
  const double dotr = 1.35;
  for (int i = 0; i <= 10; ++i) {
    double a = knobAngleN(i / 10.0);
    double dx, dy;
    polar(cx, cy, r + 5.5, a, &dx, &dy);
    cairo_set_source_rgb(cr, 0.62, 0.62, 0.62);
    cairo_arc(cr, dx, dy, dotr, 0, 2 * M_PI);
    cairo_fill(cr);
  }
  // Numeros del dial.  (Sesion 4, con el frontal de UAD delante: los ANTERIORES
  // numeros de minimo/maximo se "caian" hacia la linea del nombre, a cy+r+8, y
  // quedaban desplazados y descolgados de la perilla; ademas las posiciones no
  // seguian la ley real del pote, asi que unos numeros quedaban juntos y otros
  // huecos.)  AHORA: todos los numeros van sobre el mismo anillo (r + 12.5, justo
  // fuera de los puntos de la falda) y en el angulo EXACTO que le da la ley del
  // mando a ese valor -- las tablas DialTick se han recalculado con la ley real
  // (hpfHzFromKnob, lpfHzFromKnob, log de cada banda...).  El nombre sigue debajo,
  // a cy + r + 18, que es 9 px mas abajo: nunca se solapa.
  // numeros AL LADO de su punto (F6.2 paso 4, 30-nov, petición del titular "situar los
  // numeros a izquierda y derecha de su punto, como en la imagen de referencia").  El
  // punto esta en el anillo r+5.5; el numero va a la misma altura, separado 4 px del
  // borde del punto: mitad izquierda => alineado a la derecha (termina a la izquierda
  // del punto); mitad derecha => alineado a la izquierda; el de las 12h, ENCIMA.
  for (int i = 0; i < k.nticks; ++i) {
    const DialTick &t = k.ticks[i];
    if (!t.text) continue;
    double a = knobAngleN(t.n);
    double dx, dy;
    polar(cx, cy, r + 5.5, a, &dx, &dy);
    double gap = dotr + 2.8;
    double aa = std::fabs(a);
    if (aa > 75.0) {
      // laterales: el numero al lado del punto, a su altura (ya OK).  Los de las 9h/3h
      // (75-120°) un poco mas pegados al punto que los de 7h/5h (titular 30-nov: el
      // «20» y el «300» del HPF quedaban separados).
      double g = aa > 120.0 ? gap : dotr + 1.5;
      if (a < 0) txtTick(cr, dx - g, dy, t.text, 5.2, -1, 0.82, 0.82, 0.82);
      else       txtTick(cr, dx + g, dy, t.text, 5.2, +1, 0.82, 0.82, 0.82);
    } else if (aa > 20.0) {
      // intermedios (las 10h30 / 1h30 de los Q, 8h/4h...): SOBRE LA LINEA RADIAL de su
      // angulo -- con anclaje horizontal puro el «2» de las -45° se colgaba hacia las
      // 10 en vez de quedar entre las 10 y las 11 (peticion del titular, 30-nov:
      // "subir un poco y rotar hacia el centro").
      double tx, ty;
      polar(cx, cy, r + 5.5 + gap + 0.2, a, &tx, &ty);   // 3.6->1.5->0.2: acercados al punto
                                                         // (angulo intacto; titular 30-nov)
      txtTick(cr, tx, ty, t.text, 5.2, 0, 0.82, 0.82, 0.82);
    } else {
      // el de las 12h justo sobre el punto (bajado: con gap+3 el «0» de HF tocaba la
      // linea del encabezamiento EQUALIZER -- peticion del titular, 30-nov)
      txtTick(cr, dx, dy - dotr - 3.1, t.text, 5.2, 0, 0.82, 0.82, 0.82);
    }
  }
  // nombre del mando, debajo de los numeros de los extremos.  F6.2 paso 9 (2-dic, titular:
  // "estan demasiado abajo, subirlas a la perilla"): de cy+r+18 a cy+r+13 (el hueco libre
  // bajo el arco queda entre los numeros de las 7h/5h; probado sin solapes en el render).
  if (k.label) txt(cr, cx, cy + r + 11.5 + k.ldy, k.label, 6.2, true, 0.86, 0.86, 0.86);

  double cr_, cg, cb, chi, pR, pG, pB;
  knobRGB(k.color, &cr_, &cg, &cb, &chi, &pR, &pG, &pB);

  // sombra
  cairo_set_source_rgba(cr, 0, 0, 0, 0.55);
  cairo_arc(cr, cx, cy + 2.5, r + 2.5, 0, 2 * M_PI);
  cairo_fill(cr);
  // falda/flange metal gris (la "gallina")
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
  double ang = knobAngle(v, k);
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

// Texto que muestra una tecla: en triestado (DYN TO) y GATE/EXP el rótulo
// depende del valor; en el resto es la serigrafia del frontal.
static void btnLabel(const KnobUI &k, double v, char *buf, size_t n) {
  int sel = (int)(v + 0.5);
  if (k.param == P_DYN_TO) {
    const char *nm[3] = { "DYN", "E", "KEY" };
    snprintf(buf, n, "%s", nm[sel < 0 ? 0 : (sel > 2 ? 2 : sel)]);
  } else if (k.param == P_EXP_MODE) {
    snprintf(buf, n, "%s", v > 0.5 ? "EXP" : "GATE");
  } else {
    snprintf(buf, n, "%s", k.label);
  }
}

static double btnFont(const char *buf) {
  size_t L = strlen(buf);
  return L > 7 ? 5.6 : (L > 5 ? 6.2 : (L > 3 ? 7.0 : 7.8));
}

// ANCHO AUTO de la tecla: antes bw=40 fijo y sobraba boton por los lados. Se
// mide el texto y se le da un margen corto; bw (>0) sigue siendo un minimo.
static double btnWidth(cairo_t *cr, const KnobUI &k, const char *buf) {
  cairo_select_font_face(cr, "sans-serif", CAIRO_FONT_SLANT_NORMAL,
                         CAIRO_FONT_WEIGHT_NORMAL);
  cairo_set_font_size(cr, btnFont(buf));
  cairo_text_extents_t ext;
  cairo_text_extents(cr, buf, &ext);
  double w = ext.width + 11.0;
  if (w < 22.0) w = 22.0;            // suelo: teclas de 1-2 letras no quedan ridiculas
  return (k.bw > w) ? k.bw : w;
}

// misma medida sin contexto cairo (para el hit-test); algo mas generosa
static double btnWidthEst(const KnobUI &k, const char *buf) {
  double w = 11.0 + 0.62 * btnFont(buf) * (double)strlen(buf);
  if (w < 22.0) w = 22.0;            // mismo suelo que en btnWidth
  return (k.bw > w) ? k.bw : w;
}

// boton tipo balancin SSL (bx): rectangulo crema cuando ON / gris cuando OFF,
// texto dentro, LED de estado debajo (color opcional por parametro)
// FAST (steps == 4): el indicador/tecla de ataque rapido del canto izquierdo,
// pegado a la perilla de RELEASE.  F6.2 paso 3 (30-nov, OK del titular): fuera la
// plaqueta vertical "F.A/T/K" (en la UAD eso es solo serigrafia del canto); queda
// el LED conmutador en el canto y debajo una etiqueta sencilla "F".
// LED de estado de una TECLA (el puntito debajo del balancin).
// APAGADO, antes era un punto gris (0.16,0.17,0.16) sobre un frontal de 0.10:
// practicamente invisible, no se veia ni donde estaba el LED (queja del usuario en
// la sesion 4 - ojo, se referia a los LEDs de las TECLAS, no a los del medidor,
// que ya llevan su arreglo aparte).
// Ahora, como un LED fisico sin alimentar: CALOTA negra (el agujero del frontal),
// cuerpo casi negro con un punto del color de ese LED, y BISEL claro que dibuja la
// posicion. Encendido anade el halo de antes.
void drawStatusLed(cairo_t *cr, double x, double y, bool on,
                   double lr, double lg, double lb, double r = 2.3) {
  cairo_arc(cr, x, y, r + 1.3, 0, 2 * M_PI);
  cairo_set_source_rgb(cr, 0.030, 0.030, 0.036);
  cairo_fill(cr);
  if (on) {
    cairo_pattern_t *gl = cairo_pattern_create_radial(x, y, 0.5, x, y, r * 2.5);
    cairo_pattern_add_color_stop_rgba(gl, 0, lr, lg, lb, 0.85);
    cairo_pattern_add_color_stop_rgba(gl, 1, lr, lg, lb, 0.0);
    cairo_arc(cr, x, y, r * 2.5, 0, 2 * M_PI);
    cairo_set_source(cr, gl);
    cairo_fill(cr);
    cairo_pattern_destroy(gl);
  }
  if (on) cairo_set_source_rgb(cr, lr, lg, lb);
  else    cairo_set_source_rgb(cr, lr * 0.12 + 0.015, lg * 0.12 + 0.015, lb * 0.12 + 0.015);
  cairo_arc(cr, x, y, r, 0, 2 * M_PI);
  cairo_fill(cr);
  cairo_set_line_width(cr, 0.7);
  cairo_set_source_rgba(cr, 1, 1, 1, on ? 0.18 : 0.42);
  cairo_arc(cr, x, y, r + 0.9, 0, 2 * M_PI);
  cairo_stroke(cr);
}

void drawFastPlate(cairo_t *cr, const KnobUI &k, double v) {
  double cx = k.cx, cy = k.cy;
  bool on = v > 0.5;
  // LED conmutador en el canto (donde estaba la plaqueta) + etiqueta "F" debajo.
  // El area util de clic no cambia: hitButton sigue usa la caja de steps==4
  // (bw+8 x 38 centrada en cy+2), que envuelve LED + etiqueta.
  // Bajados a la altura del ".1" del RELEASE (el tick n=0 cae en cy + (r+12.5)*
  // cos30 ≈ cy+21): el hueco a la altura del eje (cy) lo ocuparán en el paso 4
  // los números de las 9h/10h30 (ok del titular, 30-nov).
  double lr = 0.20, lg = 0.80, lb = 0.28;           // verde SSL (ambos FAST)
  drawStatusLed(cr, cx, cy + 11.5, on, lr, lg, lb, 2.1);
  txt(cr, cx, cy + 21.0, "F", 5.4, true, 0.72, 0.72, 0.72);
}

void drawButton(cairo_t *cr, const KnobUI &k, double v) {
  if (k.steps == 4) { drawFastPlate(cr, k, v); return; }
  double cx = k.cx, cy = k.cy;
  bool on = v > 0.5;
  int sel = (int)(v + 0.5);
  double h = BTN_H;
  char buf[24];
  btnLabel(k, v, buf, sizeof buf);
  double w = btnWidth(cr, k, buf);      // ancho auto: la tecla se ajusta al texto
  // marco negro (zocalo)
  roundRect(cr, cx - w / 2 - 2, cy - h / 2 - 2, w + 4, h + 4, 3);
  cairo_set_source_rgb(cr, 0.05, 0.05, 0.055);
  cairo_fill(cr);
  // tecla
  roundRect(cr, cx - w / 2, cy - h / 2 + (on ? 1.2 : 0), w, h, 2.5);
  cairo_set_source_rgb(cr, (on || k.steps == 3) ? 0.769 : 0.40,
                       (on || k.steps == 3) ? 0.773 : 0.41,
                       (on || k.steps == 3) ? 0.749 : 0.42);
  cairo_fill(cr);
  // texto dentro de la tecla
  double fs = btnFont(buf);
  bool dark = on || k.steps == 3;
  txt(cr, cx, cy + (on ? 0.6 : 0), buf, fs, true,
      dark ? 0.06 : 0.85, dark ? 0.06 : 0.85, dark ? 0.07 : 0.85);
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
  if (k.param == P_POLARITY && on) { lr = 0.85; lg2 = 0.16; lb = 0.12; }
  drawStatusLed(cr, lx, ly, led, lr, lg2, lb, 2.3);
}

// Medidor DOBLE de reduccion (tiras GATE | COMP). Vive en el panel 1 debajo de la
// tecla GATE/EXP, como las tiras EX/G1/G2 del frontal UAD bajo su SELECT.
//   columna IZQUIERDA = GATE/EXPANDER (verdes)  m[1]
//   columna DERECHA   = COMPRESOR (GR, rojo/ambar/amarillo)  m[0]
// Escala serigrafiada 20/14/10/6/3 en el centro (la del 82E10).
// F6.2 paso 2 (30-nov): fuera el recuadro oscuro de fondo.  En el frontal UAD de
// referencia las tiras EX/G1/G2 van SERIGRAFIADAS sobre el gris normal del panel,
// sin caja; LEDs y etiquetas tal cual sobre el fondo.
void drawMeterDouble(cairo_t *cr, double x, double y, double w, double h,
                     const double m[4], int rows = N_LEDS, double lr = 4.2) {
  double xl = x + w * 0.24;         // columna GATE
  double xr = x + w * 0.76;         // columna COMP
  double xc = x + w * 0.5;          // numeros
  double yTop = y + 22.0, yBot = y + h - 8.0;
  double step = (rows > 1) ? (yBot - yTop) / (double)(rows - 1) : 0.0;

  txt(cr, xl, y + 11, "GATE", 4.6, true, 0.80, 0.80, 0.80);
  txt(cr, xr, y + 11, "COMP", 4.6, true, 0.80, 0.80, 0.80);
  txt(cr, xc, y + 11, "dB", 4.2, true, 0.62, 0.62, 0.62);

  // color de cada fila (arriba = mas reduccion)
  const double grC[5][3] = { {0.86,0.11,0.09}, {0.90,0.24,0.07}, {0.93,0.45,0.05},
                             {0.94,0.63,0.07}, {0.95,0.82,0.13} };
  const double gtC[5][3] = { {0.10,0.62,0.18}, {0.14,0.68,0.20}, {0.18,0.72,0.22},
                             {0.22,0.76,0.24}, {0.30,0.80,0.28} };

  for (int i = 0; i < rows; ++i) {
    double yy = yTop + i * step;
    double thr = LED_THR[i];
    txt(cr, xc, yy, LED_NUM[i], 5.4, true, 0.86, 0.86, 0.86);
    for (int c = 0; c < 2; ++c) {
      double cx = c ? xr : xl;
      double val = m[c ? 0 : 1];            // 0 = comp, 1 = gate
      const double *col = (c ? grC : gtC)[i];
      bool on = val >= thr;
      // LED APAGADO: cuerpo casi negro con un punto del color y BORDE claro, para
      // que se distinga del fondo del medidor (con el tinte tenue anterior las filas
      // vacias desaparecian sobre el negro y no se leia la escala).  (Sesion 4.)
      double r = on ? col[0] : col[0] * 0.10 + 0.012;
      double g = on ? col[1] : col[1] * 0.10 + 0.012;
      double b = on ? col[2] : col[2] * 0.10 + 0.012;
      if (on) {                              // halo
        cairo_pattern_t *gl = cairo_pattern_create_radial(cx, yy, 1, cx, yy, lr + 5);
        cairo_pattern_add_color_stop_rgba(gl, 0, col[0], col[1], col[2], 0.45);
        cairo_pattern_add_color_stop_rgba(gl, 1, col[0], col[1], col[2], 0.0);
        cairo_arc(cr, cx, yy, lr + 5, 0, 2 * M_PI);
        cairo_set_source(cr, gl);
        cairo_fill(cr);
        cairo_pattern_destroy(gl);
      }
      cairo_arc(cr, cx, yy, lr, 0, 2 * M_PI);
      cairo_set_source_rgb(cr, r, g, b);
      cairo_fill(cr);
      // aro: negro por dentro (da relieve) y un filete claro por fuera, mas visible
      // cuando el LED esta apagado
      cairo_set_line_width(cr, 0.8);
      cairo_set_source_rgba(cr, 0, 0, 0, on ? 0.55 : 0.75);
      cairo_arc(cr, cx, yy, lr, 0, 2 * M_PI);
      cairo_stroke(cr);
      cairo_set_line_width(cr, 0.7);
      cairo_set_source_rgba(cr, 1, 1, 1, on ? 0.16 : 0.30);
      cairo_arc(cr, cx, yy, lr + 1.0, 0, 2 * M_PI);
      cairo_stroke(cr);
      cairo_arc(cr, cx - lr * 0.26, yy - lr * 0.32, lr * 0.32, 0, 2 * M_PI);
      cairo_set_source_rgba(cr, 1, 1, 1, on ? 0.30 : 0.05);
      cairo_fill(cr);
    }
  }
}

// Medidor de NIVEL DE SALIDA (panel 3): una columna de LEDs a la derecha y la
// escala en dB a la izquierda (+6 .. -30 dBFS).  m[3] = peak con decaimiento.
// F6.2 paso 2 (30-nov): fuera también el recuadro oscuro; columna de LEDs y escala
// sobre el fondo normal del panel (como la columna 10..8 del OUTPUT de la UAD).
void drawMeterLevel(cairo_t *cr, double x, double y, double w, double h,
                    const double m[4]) {
  double xn = x + w * 0.34;         // numeros dB
  double xl = x + w * 0.74;         // columna de LEDs
  double yTop = y + 24.0, yBot = y + h - 10.0;
  double step = (N_OLEDS > 1) ? (yBot - yTop) / (double)(N_OLEDS - 1) : 0.0;

  txt(cr, x + w * 0.34, y + 11, "LEVEL", 5.2, true, 0.80, 0.80, 0.80);
  txt(cr, xl, y + 11, "dBFS", 4.2, true, 0.62, 0.62, 0.62);

  const double col[N_OLEDS][3] = { {0.86,0.11,0.09}, {0.92,0.40,0.06}, {0.94,0.66,0.08},
                                   {0.95,0.84,0.16}, {0.42,0.80,0.30}, {0.26,0.74,0.24},
                                   {0.18,0.66,0.20} };
  double pk = m[3];
  for (int i = 0; i < N_OLEDS; ++i) {
    double yy = yTop + i * step;
    bool on = pk >= OLED_THR[i];
    txt(cr, xn, yy, OLED_NUM[i], 5.6, true, 0.86, 0.86, 0.86);
    const double *c = col[i];
    double r = on ? c[0] : c[0] * 0.10 + 0.012;
    double g = on ? c[1] : c[1] * 0.10 + 0.012;
    double b = on ? c[2] : c[2] * 0.10 + 0.012;
    if (on) {
      cairo_pattern_t *gl = cairo_pattern_create_radial(xl, yy, 1, xl, yy, 10);
      cairo_pattern_add_color_stop_rgba(gl, 0, c[0], c[1], c[2], 0.45);
      cairo_pattern_add_color_stop_rgba(gl, 1, c[0], c[1], c[2], 0.0);
      cairo_arc(cr, xl, yy, 10, 0, 2 * M_PI);
      cairo_set_source(cr, gl);
      cairo_fill(cr);
      cairo_pattern_destroy(gl);
    }
    cairo_arc(cr, xl, yy, 4.6, 0, 2 * M_PI);
    cairo_set_source_rgb(cr, r, g, b);
    cairo_fill(cr);
    cairo_set_line_width(cr, 0.8);
    cairo_set_source_rgba(cr, 0, 0, 0, on ? 0.55 : 0.75);
    cairo_arc(cr, xl, yy, 4.6, 0, 2 * M_PI);
    cairo_stroke(cr);
    cairo_set_line_width(cr, 0.7);
    cairo_set_source_rgba(cr, 1, 1, 1, on ? 0.16 : 0.30);
    cairo_arc(cr, xl, yy, 5.6, 0, 2 * M_PI);
    cairo_stroke(cr);
    cairo_arc(cr, xl - 1.2, yy - 1.5, 1.5, 0, 2 * M_PI);
    cairo_set_source_rgba(cr, 1, 1, 1, on ? 0.30 : 0.05);
    cairo_fill(cr);
  }
}

// ---------------------------------------------------------------------------
// Luz del logo = oversampling EN EL CAMINO (3‑dic, titular)
// ---------------------------------------------------------------------------
// El DRIVE sobremuestrea a ×4 siempre que el pote está encendido (ESPEC §9: OS fijo,
// sin botón ni cartel).  El aviso visual es el propio logo «DML»: blanco de arranque y
// ROJO LUMINOSO mientras el OS trabaja.  El criterio es el MISMO del DSP, para que la
// luz y el sonido se enciendan y apaguen a la vez:
//   · pote encendido  -> v[P_DRIVE] > 1e‑3   (dsp.h refresh(): driveOn; el display del
//     host ya dice «OFF» con v <= 0.001 — params.h —: misma frontera)
//   · POWER off = bypass PURO (plugin.cpp): no pasa nada por el drive -> sin OS -> sin luz
//   · XXL_DRIVE_OS=1 (A/B interno con la etapa directa) -> sin luz: el logo no miente
static bool oversamplingOn(const double v[P_NPARAMS]) {
  return v[P_POWER] > 0.5 && v[P_DRIVE] > 1e-3 && driveOs() > 1;
}

}  // namespace

// ---------------------------------------------------------------------------
// Panel completo
// ---------------------------------------------------------------------------
void paint_ui(cairo_t *cr, const double v[P_NPARAMS], const double meters[4]) {
  double m[4] = { meters ? meters[0] : 0.0, meters ? meters[1] : 0.0,
                  meters ? meters[2] : 0.0, meters ? meters[3] : -140.0 };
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

  // Tornillos de las esquinas: FUERA por defecto (F6.2, 30-nov: «los tornillos
  // molestan un poco», petición del titular; en la UAD real no se ven).  Se
  // recuperan con XXL_GUI_SCREWS=1 para A/B (se lee una vez, al arrancar el GUI).
  static const bool screws = [] {
    const char *e = getenv("XXL_GUI_SCREWS");
    return e && e[0] == '1';
  }();
  if (screws) {
    drawScrew(cr, 14, 14, 6);
    drawScrew(cr, UI_W - 14, 14, 6);
    drawScrew(cr, 14, UI_H - 14, 6);
    drawScrew(cr, UI_W - 14, UI_H - 14, 6);
  }

  // ---- cabeceras de seccion con linea blanca (como la mesa) ----
  sectionHeader(cr, 0 * PANEL_W, "FILTERS", Y_FILTERS);
  sectionHeader(cr, 0 * PANEL_W, "DYNAMICS", Y_DYN, 8.0);
  // Serigrafia de grupo dentro de la seccion de dinamica, impresa ENTRE mandos
  // (la mesa pone "RATIO / COMPRESS" y "RANGE / EXPAND" en la columna izquierda).
  txt(cr, PC_L(0), Y_SILK_COMPRESS, "COMPRESS", 5.8, true, 0.66, 0.66, 0.66);
  txt(cr, PC_L(0), Y_SILK_EXPAND, "EXPAND", 5.8, true, 0.66, 0.66, 0.66);

  // F6.2 paso 6 (30-nov): UNA sola etiqueta en el panel central: «EQUALIZER» arriba
  // (grafía UAD); fuera «EQUALISER '242» arriba y «EQUALIZER» abajo.  La regla sobre la
  // fila de ruteo se queda -- sin rótulo, como la del pie del panel 1.
  sectionHeader(cr, 1 * PANEL_W, "EQUALIZER", Y_EQ);
  hline(cr, PANEL_W + 9, 2 * PANEL_W - 9, Y_EQ_ROUTING - 10.0);
  // fila de ruteo de dinamicas al pie del panel 1 (regla sin rotulo: "DYNAMICS"
  // ya encabeza la seccion arriba, y los botones se autodescriben)
  hline(cr, 9, PANEL_W - 9, Y_DYN_ROUTING - 10.0);

  // ---- panel 3: logo + salida ----
  // El logo es identitario y hace de UNIQUE indicador del oversampling (3-dic, titular,
  // que recuperamos del boton derogado): blanco al arrancar y con el DRIVE en OFF (7h),
  // ROJO LUMINOSO con halo mientras la etapa de drive trabaja a x4.  Sin cartel "OS x4"
  // y sin boton: el param P_OS sigue inerte (id 36) y el OS es fijo x4 con el pote
  // encendido.  Ver ESPEC 9 y CALIBRACION 49.
  const bool osOn = oversamplingOn(v);
  if (osOn) {
    // El rojo de siempre (1.0, 0.15, 0.08): manto amplio y suave sobre el panel + nucleo
    // ceñido al "DML".  Recortado al panel 3 y por encima de la linea del pie (y=60).
    struct Halo { double r0, r1, a; } halos[2] = { {4.0, 42.0, 0.26}, {1.5, 18.0, 0.45} };
    for (int h = 0; h < 2; ++h) {
      cairo_pattern_t *gl = cairo_pattern_create_radial(LOGO_X, LOGO_Y, halos[h].r0,
                                                        LOGO_X, LOGO_Y, halos[h].r1);
      cairo_pattern_add_color_stop_rgba(gl, 0.0, 1.0, 0.15, 0.08, halos[h].a);
      cairo_pattern_add_color_stop_rgba(gl, 1.0, 1.0, 0.15, 0.08, 0.0);
      cairo_set_source(cr, gl);
      // el manto ancho no cruza los bordes del panel ni la regla del pie
      double x0 = 2 * PANEL_W + 5.0, x1 = 3 * PANEL_W - 5.0;
      cairo_rectangle(cr, x0, 3.0, x1 - x0, 55.0);
      cairo_fill(cr);
      cairo_pattern_destroy(gl);
    }
    txtLit(cr, LOGO_X, LOGO_Y, "DML", 14, 0.99, 0.17, 0.11);   // texto encendido
  } else {
    txt(cr, LOGO_X, LOGO_Y, "DML", 14, true, 0.95, 0.95, 0.95);   // 2-dic: Apolo -> DML
  }
  txt(cr, LOGO_X, LOGO_Y + 15, "XXL 4k E", 10.5, true, 0.9, 0.9, 0.9);
  hline(cr, 2 * PANEL_W + 9, 3 * PANEL_W - 9, 60.0);
  sectionHeader(cr, 2 * PANEL_W, "INPUT", Y_INPUT, 8.0);
  sectionHeader(cr, 2 * PANEL_W, "OUTPUT", Y_OUTPUT, 8.0);
  // tira de nivel de salida (ocupa el hueco que dejo el medidor de reduccion)
  drawMeterLevel(cr, OMET_X, OMET_Y, OMET_W, OMET_H, m);

  // OVL (LED de recorte) bajo el medidor
  txt(cr, 2 * PANEL_W + 52.0, OVL_Y, "OVL", 6.4, false, 0.72, 0.72, 0.72);
  {
    bool ov = m[2] > 0.5;
    double ox = 2 * PANEL_W + 76.0;
    if (ov) {
      cairo_pattern_t *gl = cairo_pattern_create_radial(ox, OVL_Y, 0.5, ox, OVL_Y, 8);
      cairo_pattern_add_color_stop_rgba(gl, 0, 0.92, 0.12, 0.10, 0.8);
      cairo_pattern_add_color_stop_rgba(gl, 1, 0.92, 0.12, 0.10, 0.0);
      cairo_arc(cr, ox, OVL_Y, 8, 0, 2 * M_PI);
      cairo_set_source(cr, gl);
      cairo_fill(cr);
      cairo_pattern_destroy(gl);
    }
    cairo_arc(cr, ox, OVL_Y, 2.8, 0, 2 * M_PI);
    cairo_set_source_rgb(cr, ov ? 0.92 : 0.22, ov ? 0.12 : 0.06, ov ? 0.10 : 0.06);
    cairo_fill(cr);
  }

  // tiras de reduccion COMP | GATE: panel 1, bajo la tecla GATE/EXP
  drawMeterDouble(cr, MET_X, MET_Y, MET_W, MET_H, m);

  // (2-dic, titular) FUERA la etiqueta "APOLO XXL 4k E" del pie del panel 1: el nombre
  // ya vive arriba del panel 3 (logo APOLO / XXL 4k E, clic = OS x4).

  // mandos: perillas continuas y balances/botones steppers (estilo bx)
  for (int i = 0; i < N_KNOBS; ++i) {
    if (KNOBS[i].steps >= 2) drawButton(cr, KNOBS[i], v[KNOBS[i].param]);
    else drawKnob(cr, KNOBS[i], v[KNOBS[i].param]);
  }

  // Version en la esquina inferior derecha del panel 3 (fondo oscuro): texto
  // blanco tenue, 9 px efectivos con escala 1.5.
  {
    const char *ver = "v" DML_VERSION;
    cairo_select_font_face(cr, "sans-serif", CAIRO_FONT_SLANT_NORMAL,
                           CAIRO_FONT_WEIGHT_NORMAL);
    cairo_set_font_size(cr, 6.0);
    cairo_text_extents_t ext;
    cairo_text_extents(cr, ver, &ext);
    cairo_set_source_rgba(cr, 1, 1, 1, 0.42);
    cairo_move_to(cr, UI_W - 3.0 - ext.x_bearing - ext.width,
                  UI_H - 4.0);   // linea base: texto sin descendentes
    cairo_show_text(cr, ver);
  }
}

// ---------------------------------------------------------------------------
// Editor X11 (mecanismo identico al del Bus-Comp, probado en REAPER 7.84)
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
  double dragStartY = 0, dragStartV = 0;
  // Sensibilidad del raton, reequilibrada a peticion del usuario:
  //  - ANTES: arrastre de 34 px LOGICOS (= 51 px en pantalla) para recorrer TODO
  //    el rango -> demasiado rapido (30 dB en dos dedos de raton), y rueda al 1 %
  //    por golpe -> demasiado lento.
  //  - AHORA: DRAG_STEP px logicos por recorrido completo (= 270 px en pantalla,
  //    un arrastre largo y comodo) y WHEEL_STEP = 2 % del recorrido por golpe.
  //    Un golpe de rueda equivale asi a ~4 px de arrastre: ambas vias coherentes.
  static constexpr double DRAG_STEP = 180.0;     // px logicos por recorrido completo
  static constexpr double WHEEL_STEP = 0.02;     // 2 % del recorrido por golpe de rueda
  int lastPressKnob = -1;
  unsigned long lastPressMs = 0;
  bool grabbed = false;

  void releaseGrab() {
    if (!grabbed) return;
    XLockDisplay(dpy);
    XUngrabPointer(dpy, CurrentTime);
    XFlush(dpy);
    XUnlockDisplay(dpy);
    grabbed = false;
  }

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

  // Teclas balancin/triestado (steps >= 2): se dibujan como rectangulo bw x 20
  // + zocalo + LED debajo -> el area de clic es rectangular, no circular.
  // Teclas: gana la cuya centro este mas cerca del punto (dentro del area).
  int hitButton(double x, double y) {
    int best = -1;
    double bd = 1e9;
    for (int i = 0; i < N_KNOBS; ++i) {
      if (KNOBS[i].steps < 2) continue;
      char b2[24];
      btnLabel(KNOBS[i], val(KNOBS[i].param), b2, sizeof b2);
      double w = btnWidthEst(KNOBS[i], b2) + 10.0, h = BTN_H + 10.0;
      double oy = 2.0;
      // FAST (steps==4): LED+F bajados a la altura del ".1" (F6.2 paso 3) => la
      // caja de clic sigue envolviendo el conjunto (cy+1..cy+25 → centro cy+10)
      if (KNOBS[i].steps == 4) { w = KNOBS[i].bw + 8.0; h = 26.0 + 12.0; oy = 11.0; }
      double ddx = x - KNOBS[i].cx, ddy = y - (KNOBS[i].cy + oy);
      if (std::fabs(ddx) <= w / 2 && std::fabs(ddy) <= h / 2) {
        double d = ddx * ddx + ddy * ddy;
        if (d < bd) { bd = d; best = i; }
      }
    }
    return best;
  }

  // Perillas continuas: gana la mas cercana dentro del radio, asi dos mandos
  // proximos no se roban el clic segun el orden de la tabla.
  int hitKnob(double x, double y) {
    int best = -1;
    double bd = 1e9;
    for (int i = 0; i < N_KNOBS; ++i) {
      if (KNOBS[i].steps >= 2) continue;      // las teclas van por hitButton
      double dx = x - KNOBS[i].cx, dy = y - KNOBS[i].cy;
      double rr = KNOBS[i].r + 12;
      double d = dx * dx + dy * dy;
      if (d <= rr * rr && d < bd) { bd = d; best = i; }
    }
    return best;
  }

  void paint() {
    if (!surf || !buf) return;
    double v[P_NPARAMS];
    for (int i = 0; i < P_NPARAMS; ++i) v[i] = val(i);
    double mm[4] = { 0.0, 0.0, 0.0, -140.0 };  // OJO: meters() escribe 4 valores
    sink->meters(mm);
    XLockDisplay(dpy);
    cairo_t *cb = cairo_create(buf);
    cairo_scale(cb, UI_SCALE, UI_SCALE);
    paint_ui(cb, v, mm);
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
      int k = hitButton(x, y);           // teclas primero
      if (k < 0) k = hitKnob(x, y);
      if (k < 0) return;
      int pid = KNOBS[k].param;
      const ParamDef &d = PARAM_DEFS[pid];
      double dir = button == 4 ? 1.0 : -1.0;
      if (d.stepped) setVal(pid, val(pid) + dir);      // setVal cierra en min/max
      else setVal(pid, knobVal(knobPos(val(pid), KNOBS[k]) + dir * WHEEL_STEP, KNOBS[k]));
      paint();
      return;
    }
    if (button != 1) return;
    // CLIC EN TECLA: balancin de 2 = conmutar; triestado (DYN TO) = rotar
    // DYN -> E -> KEY. Sin esto, un clic en una tecla no hacia nada (solo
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
      // (el clic del logo APOLO que conmutaba OS fue DEROGADO 2-dic: OS fijo x4)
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
        dragStartY = y;
        dragStartV = val(KNOBS[k].param);
        // captura el puntero: el release (dentro o fuera) nos llega siempre y
        // los MotionNotify llegan con coordenadas relativas a nuestra ventana
        XGrabPointer(dpy, win, False,
                     ButtonReleaseMask | PointerMotionMask | ButtonPressMask,
                     GrabModeAsync, GrabModeAsync, win, None, CurrentTime);
        grabbed = true;
      }
    } else {
      if (dragKnob >= 0) { dragKnob = -1; releaseGrab(); }
    }
  }

  // Arrastre en el espacio "n" del recorrido (0 = las 7h, 1 = las 5h): asi los
  // ejes logaritmicos y los invertidos (THRESHOLD, Q) se comportan igual que un
  // pote real: subir = girar a la derecha (horario).
  void onMotion(double x, double y, unsigned state) {
    x /= UI_SCALE;
    y /= UI_SCALE;
    if (dragKnob < 0) return;
    if (!(state & Button1Mask)) { dragKnob = -1; releaseGrab(); return; }
    const KnobUI &k = KNOBS[dragKnob];
    double dy = dragStartY - y;
    double n = knobPos(dragStartV, k) + dy / DRAG_STEP;
    setVal(k.param, knobVal(n, k));
    needPaint = true;
  }

  void loop() {
    pollfd pf;
    pf.fd = ConnectionNumber(dpy);
    pf.events = POLLIN;
    double lastM[4] = { -1e9, -1e9, -1e9, -1e9 };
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
            if (ev.xbutton.window == win || dragKnob >= 0)
              onButton(ev.xbutton.x, ev.xbutton.y, ev.xbutton.button, false);
            break;
          case MotionNotify:
            if (ev.xmotion.window == win || dragKnob >= 0) {
              while (XPending(dpy)) {
                XEvent peek;
                XPeekEvent(dpy, &peek);
                if (peek.type != MotionNotify || peek.xmotion.window != win) break;
                XNextEvent(dpy, &ev);
              }
              onMotion(ev.xmotion.x, ev.xmotion.y, ev.xmotion.state);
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
      double mm[4];
      sink->meters(mm);
      unsigned long t = nowMs();
      // Redibuja si cambia alguna tira de reduccion, el OVL o el nivel de salida
      // (este ultimo con umbral de 0.5 dB, para que la tira se vea caer fluida).
      if ((std::fabs(mm[0] - lastM[0]) > 0.02 || std::fabs(mm[1] - lastM[1]) > 0.02 ||
           (mm[2] > 0.5) != (lastM[2] > 0.5) || std::fabs(mm[3] - lastM[3]) > 0.5)
          && t - lastPaint > 38) {
        paint();
        lastPaint = t;
        lastM[0] = mm[0]; lastM[1] = mm[1]; lastM[2] = mm[2]; lastM[3] = mm[3];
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

  im->atomRedraw = XInternAtom(dpy, "DML_REDRAW", False);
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
    XStoreName(dpy, w, "DML XXL 4k E");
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
  XFlush(impl->dpy);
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

// render offscreen para el mini-host / tests (meters: [comp, gate, ovl, pkdB])
extern "C" EXPORT int dml_xxl4ke_render_png(const char *path, const double *v,
                                              const double *meters) {
  double dv[P_NPARAMS];
  // v == NULL -> defaults.  Con v, una entrada NaN deja el DEFAULT de ese param (así un
  // test puede pintar «defaults + DRIVE a 0.6» sin conocer los 39 valores de fábrica).
  if (v) {
    for (int i = 0; i < P_NPARAMS; ++i)
      dv[i] = std::isnan(v[i]) ? PARAM_DEFS[i].def : v[i];
  } else {
    for (int i = 0; i < P_NPARAMS; ++i) dv[i] = PARAM_DEFS[i].def;
  }
  double mm[4] = { meters ? meters[0] : 0.0, meters ? meters[1] : 0.0,
                   (meters && meters[2] > 0.5) ? 1.0 : 0.0,
                   meters ? meters[3] : -140.0 };
  cairo_surface_t *s = cairo_image_surface_create(CAIRO_FORMAT_RGB24, WIN_W, WIN_H);
  cairo_t *cr = cairo_create(s);
  cairo_scale(cr, UI_SCALE, UI_SCALE);
  paint_ui(cr, dv, mm);
  int st = cairo_surface_write_to_png(s, path);
  cairo_destroy(cr);
  cairo_surface_destroy(s);
  return st == CAIRO_STATUS_SUCCESS ? 0 : 1;
}
