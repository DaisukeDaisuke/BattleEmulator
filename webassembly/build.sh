#!/usr/bin/env bash
set -euo pipefail
root=$(cd "$(dirname "$0")/.." && pwd)
branch=${BRANCH_NAME:-barabosu_new_arugo}
output=${OUTPUT_DIR:-$root/public}
while (($#)); do
  case $1 in
    --branch) branch=$2 ;;
    --output) output=$2 ;;
    *) echo "Unknown argument: $1" >&2; exit 2 ;;
  esac
  shift 2
done
out=$(realpath -m "$output/branches/$branch")
mkdir -p "$out/barabosu"
cd "$root"
gen=$(mktemp -d /tmp/barabosu-wasm.XXXXXX)
trap 'rm -rf "$gen"' EXIT
cp -r camera "$gen/"
node "$gen/camera/build_freecam_fast_generated.mjs"
em++ main.cpp lcg.cpp BattleEmulator.cpp BaramosSearch.cpp HeroActions.cpp EnemyActions.cpp camera.cpp debug.cpp \
  -I"$gen/camera" -DBARAMOS=1 -std=c++20 -ffp-contract=off -O3 \
  -sALLOW_MEMORY_GROWTH=1 -sENVIRONMENT=worker,web -sWASM_BIGINT=1 -sINVOKE_RUN=0 \
  -sFILESYSTEM=0 -sWASM_ASYNC_COMPILATION=0 -sSINGLE_FILE=1 -sSTACK_SIZE=512000 \
  "-sEXPORTED_FUNCTIONS=['_wasm_prepare_input','_wasm_get_last_error','_wasm_bruteforce_range','_wasm_get_turn_processed','_wasm_get_found_seeds','_wasm_get_found_turn','_wasm_get_input_turns','_wasm_search_dump']" \
  "-sEXPORTED_RUNTIME_METHODS=['ccall','cwrap','UTF8ToString']" -o "$out/barabosu/emulator.js"
cp webassembly/baramos-ocr.js "$out/"
printf '[{"id":"barabosu","label":"バラモス","branch":"%s","module":"branches/%s/barabosu/emulator.js","defaultThreads":4}]\n' "$branch" "$branch" > "$out/manifest.json"
