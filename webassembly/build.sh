#!/usr/bin/env bash
set -euo pipefail
root=$(cd "$(dirname "$0")/.." && pwd)
branch=${BRANCH_NAME:-hagure_new_arugo}
output=${OUTPUT_DIR:-$root/public}
while (($#)); do
    case $1 in
        --branch) branch=$2 ;;
        --output) output=$2 ;;
        *) echo "Unknown option: $1" >&2; exit 2 ;;
    esac
    shift 2
done
[[ $branch =~ ^[a-zA-Z0-9_-]+$ ]] || exit 2
out="$output/branches/$branch"
mkdir -p "$out/hagure"
(cd "$root/camera" && node build_freecam_fast_generated.mjs)
em++ "$root"/{WebApi,HagureSearch,BattleEmulator,camera}.cpp -std=c++20 -O3 -ffp-contract=off -fexceptions --no-entry \
    -sALLOW_MEMORY_GROWTH=1 -sENVIRONMENT=worker,web -sWASM_BIGINT=1 -sFILESYSTEM=0 \
    -sWASM_ASYNC_COMPILATION=0 -sSINGLE_FILE=1 -sSTACK_SIZE=512000 \
    "-sEXPORTED_FUNCTIONS=['_wasm_prepare_input','_wasm_get_last_error','_wasm_bruteforce_range','_wasm_get_turn_processed','_wasm_get_found_seeds','_wasm_get_found_turn','_wasm_get_input_turns','_wasm_search_dump']" \
    "-sEXPORTED_RUNTIME_METHODS=['ccall','cwrap','UTF8ToString']" -o "$out/hagure/emulator.js"
printf '[{"id":"hagure","label":"はぐれメタル1体","branch":"%s","module":"branches/%s/hagure/emulator.js","defaultThreads":4}]\n' "$branch" "$branch" > "$out/manifest.json"
