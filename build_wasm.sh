#!/bin/sh
# Builds the C++ engine to WebAssembly (web/engine.js + web/engine.wasm).
# Needs Emscripten: in a new terminal first run  source ~/emsdk/emsdk_env.sh
set -e
cd "$(dirname "$0")"
command -v em++ >/dev/null 2>&1 || { echo "em++ not found. Run: source ~/emsdk/emsdk_env.sh"; exit 1; }
em++ -std=c++17 -O2 src/main.cpp -o web/engine.js \
  -sMODULARIZE -sEXPORT_NAME=createEngine -sEXPORTED_FUNCTIONS=_run \
  -sEXPORTED_RUNTIME_METHODS=cwrap -sALLOW_MEMORY_GROWTH -sENVIRONMENT=web
echo "Built web/engine.js and web/engine.wasm."
echo "Play it:  cd web && python3 -m http.server 8000   then open http://localhost:8000"
