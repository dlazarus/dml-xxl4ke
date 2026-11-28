# Helpers X11 para probar la GUI embebida en REAPER

Dos programitas pequeños, hechos a mano en sesión (estaban en `/tmp` y se pierden;
quedan aquí versionados).

## xwininfo.c — geometría de la ventana del plugin

```sh
cc -O1 -o xwininfo xwininfo.c -lX11
./xwininfo | grep 612        # la ventana del CLAP mide 612x819
```

Vuelca el árbol completo de ventanas con nombre, clase, tamaño y **posición
absoluta en pantalla** (`XTranslateCoordinates` al root). Es la forma fiable de
saber dónde está la GUI embebida antes de tirar un clic: en REAPER 7.84 la ventana
del plugin ha estado en `abs(1274,168)` con tamaño `612x819`, dentro del marco FX
de `930x983` en `abs(983,31)`.

**Escala lógico→pantalla**: el frontal se pinta a 1.5× (lógico 408x546 → 612x819).
Para clicar un control en `(lx, ly)` lógicos: pantalla = `(absx + 1.5*lx, absy + 1.5*ly)`.

## xdrag.c — arrastre sintético con XTEST

```sh
cc -O1 -o xdrag xdrag.c -lX11 -lXtst        # OJO: -lXtst, sin eso no enlaza
./xdrag x0 y0 x1 y1 [pasos]                 # mueve, pulsa Boton1, arrastra, suelta
```

**Aviso**: sobre la ventana *embebida* de REAPER en GNOME/mutter estos eventos
XTEST no siempre llegan al cliente, y el primer salto absoluto del puntero lo
ignora el compositor. Para pruebas de arrastre reales usar
**`test/apolo-drag.py`** (dispositivo uinput `apolo-mouse.py`, con el "wake up" de
7 px + 0.14 s + 0.20 s antes de pulsar). `xdrag` vale como sondeo rápido en
ventanas X11 normales y para comprobar focos/botones.
