#!/usr/bin/env python3
"""Arrastre real (uinput) usando el mismo puntero absoluto de la extension.

Uso: apolo-drag.py X0 Y0 X1 Y1 [pasos]   -> pulsa, arrastra y suelta; despues
mueve el puntero 60 px SIN boton (para comprobar que no queda "enganchado").
"""
import importlib.util
import sys
import time

SRC = "/home/dani/Apolo/.pi-agent/bin/apolo-mouse.py"
spec = importlib.util.spec_from_file_location("am", SRC)
am = importlib.util.module_from_spec(spec)
spec.loader.exec_module(am)

x0, y0, x1, y1 = (int(a) for a in sys.argv[1:5])
steps = int(sys.argv[5]) if len(sys.argv) > 5 else 12

fd = am.create_device()
# EL PRIMER SALTO ABSOLUTO del dispositivo uinput, justo despues de que el puntero
# lo haya movido otro dispositivo (ydotool de la extension), se ignora en
# GNOME/mutter: hay que "despertar" al compositor con un primer bote y luego ya si
# el salto real.  Sin esto, el button press cae en la posicion anterior del puntero
# y el test sale falseado (se detect6 clicando DYN IN en vez de arrastrar TRIM).
am.move_events(fd, x0 + 7, y0 + 7)
time.sleep(0.14)
am.move_events(fd, x0, y0)
time.sleep(0.20)
am.write_events(fd, [am.ev(am.EV_KEY, am.BTN_LEFT, 1), am.ev(am.EV_SYN, am.SYN_REPORT, 0)])
time.sleep(0.06)
for i in range(1, steps + 1):
    am.move_events(fd, x0 + (x1 - x0) * i // steps, y0 + (y1 - y0) * i // steps)
    time.sleep(0.015)
time.sleep(0.04)
am.write_events(fd, [am.ev(am.EV_KEY, am.BTN_LEFT, 0), am.ev(am.EV_SYN, am.SYN_REPORT, 0)])
time.sleep(0.06)
# sin boton: si el drag se qued6 armado, esto seguiria moviendo el valor
am.move_events(fd, x1 + 70, y1 + 70)
time.sleep(0.05)
