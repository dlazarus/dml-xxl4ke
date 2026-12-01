#!/usr/bin/env bash
# Apolo XXL 4k E — construir (y opcionalmente instalar) el plugin CLAP.
#   ./build.sh           -> build/dmlxxl4ke.clap + build/clap_host_test + probes
#   ./build.sh install   -> además copia a ~/.clap/
set -euo pipefail
cd "$(dirname "$0")"

# Cabeceras CLAP 1.2.9 (ya incluidas en el repo local; si faltan, se clonan)
if [ ! -f third_party/clap/include/clap/entry.h ]; then
  echo "Clonando SDK CLAP (1.2.9)..."
  git clone --depth 1 --branch 1.2.9 https://github.com/free-audio/clap third_party/clap
fi

mkdir -p build
cd build
cmake -DCMAKE_BUILD_TYPE=Release .. >/dev/null
make -j"$(nproc)"

if [ -x ./clap_host_test ] && [ -f dmlxxl4ke.clap ]; then
  timeout 60 ./clap_host_test dmlxxl4ke.clap | tail -1
fi

if [ "${1:-}" = "install" ]; then
  mkdir -p "$HOME/.clap"
  cp -f dmlxxl4ke.clap "$HOME/.clap/"
  echo "Instalado en ~/.clap/dmlxxl4ke.clap"
fi
