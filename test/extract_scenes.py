#!/usr/bin/env python3
"""Extrae las 10 escenas de test-xxl4ke.rpp a test/rt/demos_scenes.txt para
`probe_demos` (F5.7.2).  Fuente de verdad = el propio .rpp (los estados los
escribio make_rpp.py desde params.h).

Lineas: nombre  wav  pos  len  vol_item  estado_llano("xxl4ke2 ...")
  python3 test/extract_scenes.py        # -> test/rt/demos_scenes.txt
"""
import base64
import os
import re

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))


def extraer(rpp):
    t = open(rpp, encoding='utf-8').read()
    lines = []
    for tr in re.split(r'\n  <TRACK \{', t)[1:]:
        name = re.search(r'NAME "(.*?)"', tr).group(1)
        m = re.search(r'<STATE\n(.*?)\n\s*>', tr, re.S)
        if not m:
            continue
        plain = base64.b64decode(''.join(l.strip() for l in m.group(1).splitlines()
                                         )).decode().strip()
        it = re.search(r'<ITEM\n(.*?)(?=\n    <ITEM|\n  >)', tr, re.S)
        it = it.group(1) if it else tr          # el VOLPAN del ITEM, no el de pista
        pos = re.search(r'POSITION ([\d.]+)', it).group(1)
        ln = re.search(r'LENGTH ([\d.]+)', it).group(1)
        vol = re.search(r'VOLPAN ([\d.]+)', it).group(1)
        wav = re.search(r'FILE "Media/(.*?)"', it).group(1)
        lines.append(f"{name}\t{wav}\t{pos}\t{ln}\t{vol}\t{plain}")
    return lines


if __name__ == '__main__':
    lines = extraer(os.path.join(ROOT, 'test-xxl4ke.rpp'))
    os.makedirs(os.path.join(ROOT, 'test', 'rt'), exist_ok=True)
    out = os.path.join(ROOT, 'test', 'rt', 'demos_scenes.txt')
    open(out, 'w', encoding='utf-8').write("\n".join(lines) + "\n")
    print(f"{len(lines)} escenas -> {out}")
