/* volcado arbol de ventanas X11: nombre, clase, geometria absoluta */
#include <X11/Xlib.h>
#include <X11/Xatom.h>
#include <X11/Xutil.h>
#include <stdio.h>
#include <string.h>

static Display *d;

static void walk(Window w, int depth) {
  Window root, parent, *ch = 0;
  unsigned n = 0;
  unsigned wx, wy, ww, wh, bd, dp;
  int rx, ry;
  XWindowAttributes wa;
  char *name = 0, *cls = 0;

  if (!XQueryTree(d, w, &root, &parent, &ch, &n)) return;
  if (XGetGeometry(d, w, &root, &rx, &ry, &ww, &wh, &bd, &dp)) {
    int ax = 0, ay = 0;
    Window ch0; XTranslateCoordinates(d, w, root, 0, 0, &ax, &ay, &ch0);
    XFetchName(d, w, &name);
    XClassHint ch2 = {0,0};
    if (XGetClassHint(d, w, &ch2)) cls = ch2.res_name;
    if (!XGetWindowAttributes(d, w, &wa)) wa.map_state = 0;
    if (depth <= 4 || (name && *name) || (cls && *cls)) {
      printf("%*swin 0x%08lx  %ux%u  abs(%d,%d) map=%d  name=\"%s\" class=%s\n",
             depth * 2, "", w, ww, wh, ax, ay, wa.map_state,
             name ? name : "", cls ? cls : "");
    }

    if (name) XFree(name);
  }
  for (unsigned i = 0; i < n; ++i)
    if (depth < 6) walk(ch[i], depth + 1);
  if (ch) XFree(ch);
}

int main(void) {
  d = XOpenDisplay(0);
  if (!d) { fprintf(stderr, "sin display\n"); return 1; }
  walk(DefaultRootWindow(d), 0);
  XCloseDisplay(d);
  return 0;
}
