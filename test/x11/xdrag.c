/* arrastre con XTEST: mover a (x0,y0), pulsar boton1, mover a (x1,y1), soltar.
 * Uso: xdrag x0 y0 x1 y1 [pasos]  ; opcional despues: xmove x y (solo mover) */
#include <X11/Xlib.h>
#include <X11/extensions/XTest.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <unistd.h>

int main(int argc, char **argv) {
  Display *d = XOpenDisplay(0);
  if (!d) { fprintf(stderr, "sin display\n"); return 1; }
  if (argc >= 3 && !strcmp(argv[1], "move")) {
    XTestFakeMotionEvent(d, -1, atoi(argv[2]), atoi(argv[3]), CurrentTime);
    XFlush(d); XCloseDisplay(d); return 0;
  }
  if (argc < 5) { fprintf(stderr, "uso: xdrag x0 y0 x1 y1 [pasos]\n"); return 1; }
  int x0 = atoi(argv[1]), y0 = atoi(argv[2]);
  int x1 = atoi(argv[3]), y1 = atoi(argv[4]);
  int steps = argc > 5 ? atoi(argv[5]) : 12;
  XTestFakeMotionEvent(d, -1, x0, y0, CurrentTime);
  XFlush(d); usleep(60000);
  XTestFakeButtonEvent(d, 1, True, CurrentTime);
  XFlush(d); usleep(60000);
  for (int i = 1; i <= steps; ++i) {
    int x = x0 + (x1 - x0) * i / steps;
    int y = y0 + (y1 - y0) * i / steps;
    XTestFakeMotionEvent(d, -1, x, y, CurrentTime);
    XFlush(d); usleep(12000);
  }
  usleep(40000);
  XTestFakeButtonEvent(d, 1, False, CurrentTime);
  XFlush(d); usleep(40000);
  /* y despues SOLO mover, sin boton: no debe cambiar nada (prueba del grab) */
  XTestFakeMotionEvent(d, -1, x1 + 60, y1 + 60, CurrentTime);
  XFlush(d);
  XCloseDisplay(d);
  return 0;
}
