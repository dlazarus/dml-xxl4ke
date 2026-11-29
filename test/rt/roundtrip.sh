#!/usr/bin/env bash
# round-trip de presets por REAPER, headless (F5.7.1).
#
#   ./test/rt/roundtrip.sh
#
# 1) genera test/rt/rt.rpp (1 pista, 38 valores no-default)
# 2) REAPER lo abre (el plugin hace clap.state LOAD) y lo guarda con -saveas  -> rt_out1.rpp
# 3) REAPER abre rt_out1 y vuelve a guardar                              -> rt_out2.rpp
# 4) decodifica los <STATE> y compara contra rt_vals.txt
#    Exito: RT1 y RT2 EXACTOS 39/39 y RT2 == RT1 byte a byte.
cd "$(dirname "$0")/../.." || exit 1
RT="$PWD/test/rt"
python3 test/make_rt_rpp.py || exit 1

run_reaper() {   # $1=in.rpp $2=out.rpp
  rm -f "$2"
  timeout 25 reaper -nosplash -ignoreerrors -newinst -saveas "$2" "$1" >/tmp/rt_reaper.log 2>&1
  pkill -TERM -x reaper 2>/dev/null
  sleep 1
  pkill -KILL -x reaper 2>/dev/null
  [ -f "$2" ] || { echo "FALLO: REAPER no escribio $2 (ver /tmp/rt_reaper.log)"; exit 1; }
}
run_reaper "$RT/rt.rpp"     "$RT/rt_out1.rpp"
run_reaper "$RT/rt_out1.rpp" "$RT/rt_out2.rpp"

python3 - <<'EOF' || exit 1
import base64, re, sys
def blob(path):
    t = open(path).read()
    m = re.search(r'<STATE\n(.*?)\n\s*>\n', t, re.S)
    return base64.b64decode(''.join(l.strip() for l in m.group(1).splitlines())).decode()
ref = open('test/rt/rt_vals.txt').read().split()[1:]
b1 = blob('test/rt/rt_out1.rpp'); b2 = blob('test/rt/rt_out2.rpp')
ok = True
for name, b in (("RT1", b1), ("RT2", b2)):
    g = b.split()[1:]
    bad = [(i, a, c) for i, (a, c) in enumerate(zip(ref, g)) if float(a) != float(c)]
    good = not bad and len(g) == 39 and b.startswith('xxl4ke2')
    print(f"{name}: {'EXACTO 39/39' if good else ('FALLO ' + str(bad))}")
    ok &= good
same = b1 == b2
print("RT2 == RT1 (bytes del state):", same)
sys.exit(0 if ok and same else 1)
EOF
rc=$?
echo "roundtrip: $([ $rc -eq 0 ] && echo 'TODO OK' || echo 'HAY FALLOS')"
exit $rc
