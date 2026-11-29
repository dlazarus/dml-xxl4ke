#!/usr/bin/env bash
# ab.sh — A/B de escucha del SSL4K sin recompilar.
#
# Las leyes nuevas se eligen por VARIABLE DE ENTORNO (se leen al arrancar el
# proceso del host), así que cada A/B es relanzar REAPER con la variable puesta.
# Este script cierra REAPER, lo vuelve a abrir con el proyecto de prueba y
# VERIFICA que la variable haya llegado de verdad al proceso (lee /proc/<pid>/environ).
#
#   ./ab.sh                                   # build normal (lo que quedó fijado)
#   ./ab.sh XXL_EQ_PLAW=0                     # ley pole-Q VIEJA (campanas estrechas)
#   ./ab.sh XXL_EQ_SHELF_1P=0                 # estante RBJ de 2º orden en vez de 1º
#   ./ab.sh XXL_EQ_SHELF_K=0.7                # esquina del estante desplazada
#   ./ab.sh XXL_DRIVE_EXP=2                   # DRIVE más fino abajo (1.4 % THD en 0.25)
#   ./ab.sh XXL_DRIVE_MK=4                    # make-up ~4 dB para oír carácter a nivel igualado
#   ./ab.sh XXL_GATE_HYST=8                   # puerta más perezosa
#   ./ab.sh XXL_EXP_SPEC=0                    # EXPANSOR con la ley vieja 1,5:1 (GR 0,5 dB/dB);
#                                             #  defecto 1 = spec 2:1 (GR 1,0 dB/dB, sesión 9)
#   ./ab.sh XXL_DRIVE_MAP=phys                # DRIVE: circuito crudo (ganancia + limitación)
#   ./ab.sh XXL_DRIVE_MODEL=tanh              # DRIVE: modelo VIEJO (tanh + c2 + estante LF)
#   ./ab.sh XXL_DRIVE_ZG=36                   # DRIVE: engancha antes (más gain antes del zener)
#   ./ab.sh XXL_DRIVE_ZW=0.03                 # DRIVE: recorte más duro (menos log post-codo)
#   ./ab.sh XXL_DRIVE_LP=3                    # DRIVE: más pendiente anti-alias (menos alias)
#   ./ab.sh XXL_DRIVE_EXP=2 XXL_DRIVE_MK=4    # varias a la vez
#
# Tablas de referencia: docs/CALIBRACION.md §10 (EQ) §11 (DRIVE viejo) §13 (puerta)
# §17 (clicks de botones) §18 (DRIVE zener 82E149) §19-20 (ataque del compresor).
cd "$(dirname "$0")" || exit 1

# -x reaper = solo el binario "reaper"; no mata este script ni a su shell.
pkill -TERM -x reaper 2>/dev/null
sleep 2
pkill -KILL -x reaper 2>/dev/null

# setsid (no solo nohup): si el launch sale en el grupo de procesos del shell que llama
# (p.ej. desde la tool bash de un agente), al terminar ese comando el grupo se limpia y
# REAPER MORIA a los pocos segundos aunque arrancaba bien.  setsid + </dev/null lo saca de
# la sesion y sobrevive.  (3 relanzamientos muertos el 29-nov antes de esto.)
setsid nohup env "$@" reaper "$PWD/test-xxl4ke.rpp" >/tmp/reaper-xxl.log 2>&1 < /dev/null &
disown 2>/dev/null
sleep 9

pid=$(pgrep -x reaper | head -1)
if [ -z "$pid" ]; then
  echo "FALLO: REAPER no ha arrancado; mira /tmp/reaper-xxl.log"
  exit 1
fi
sleep 8
if ! kill -0 "$pid" 2>/dev/null; then
  echo "AVISO: REAPER (pid $pid) ha muerto tras 8 s; mira /tmp/reaper-xxl.log"
fi
echo "REAPER pid=$pid con:"
tr '\0' '\n' < "/proc/$pid/environ" | grep '^XXL_' | sed 's/^/  /' || echo "  (sin variables XXL_ = build por defecto)"
n=$(grep -ci "cannot get card" /tmp/reaper-xxl.log)
[ "$n" -gt 0 ] && echo "AVISO: $n errores de tarjeta ALSA (¿UMC1820 apagada?) -> sin sonido"
echo "Proyecto: $PWD/test-xxl4ke.rpp   (Space = play; las 10 demos van por rangos de compás)"
