#!/usr/bin/env bash
set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
OUTPUT_DIR="${OUTPUT_DIR:-${ROOT}/public}"
BRANCH_NAME="${BRANCH_NAME:-burudoga_v9_new_arugo}"
ALL_MODES=0
HERB_FLAG=""
INVENTORY_FLAGS=()

while [[ $# -gt 0 ]]; do
  case "$1" in
    --all-modes)
      ALL_MODES=1
      shift
      ;;
    --branch)
      BRANCH_NAME="$2"
      shift 2
      ;;
    --output)
      OUTPUT_DIR="$2"
      shift 2
      ;;
    -Dno_seisui|-Dno_seisui=ON|-Dno_seisui=1)
      INVENTORY_FLAGS+=(-Dno_seisui=1)
      shift
      ;;
    -Dno_seisui=OFF|-Dno_seisui=0)
      INVENTORY_FLAGS+=(-Dno_seisui=0)
      shift
      ;;
    -Dyakusou=*)
      count="${1#*=}"
      if [[ ! "$count" =~ ^(0|[1-9][0-9]{0,2})$ ]] || (( count > 349 )); then
        echo 'yakusou must be an integer from 0 to 349' >&2
        exit 1
      fi
      HERB_FLAG="$1"
      shift
      ;;
    *)
      echo "Unknown argument: $1"
      exit 1
      ;;
  esac
done

# ------------------------------------------------------------
# ブランチごとのビルド variant 定義
# 形式:
#   variant_name:compiler_defines
# ------------------------------------------------------------
declare -A BRANCH_VARIANTS

while read -r level weapon shield native web; do
  [[ "$level" == lv* ]] || continue
  # Lv4 fan and copper builds are native-only, including with --all-modes.
  [[ "$level" == lv4 && "$weapon" != heisi ]] && continue
  herbs="$HERB_FLAG"
  if [[ "$ALL_MODES" == 0 && "$level" != lv4 ]]; then
    [[ "$level" == lv2 && "$weapon" == heisi && "$shield" == tate ]] || continue
    herbs="${HERB_FLAG:--Dyakusou=4}"
  fi
  flags="-D${level}=1 -D${weapon}=1 -D${shield}=1 ${herbs}"
  BRANCH_VARIANTS[burudoga_v9_new_arugo]+="burudoga_${web}: ${flags}"$'\n'
  # An explicit water override already selects a single inventory for all builds.
  if [[ "$ALL_MODES" == 0 && "$level" == lv2 && ${#INVENTORY_FLAGS[@]} == 0 ]]; then
    BRANCH_VARIANTS[burudoga_v9_new_arugo]+="burudoga_${web}_no_seisui: ${flags} -Dno_seisui=1"$'\n'
  fi
done < "${ROOT}/BurudogaModes.txt"



#BRANCH_VARIANTS[webassembly]="
#default:-DMULTITHREADING=0
#"

# 未定義ブランチ用フォールバック
DEFAULT_VARIANTS="
default:
"

SRC_FILES=(
  main.cpp
  lcg.cpp
  BattleEmulator.cpp
  camera.cpp
  debug.cpp
  ActionOptimizer.cpp
  BurudogaSearch.cpp
)

EMCC_FLAGS=(
  -std=c++20
  -O3
  -sALLOW_MEMORY_GROWTH=1
  -sENVIRONMENT=worker,web
  -sWASM_BIGINT=1
  -sNO_EXIT_RUNTIME=1
  -sINVOKE_RUN=0
  -sFILESYSTEM=0

  -sWASM_ASYNC_COMPILATION=0
  -sSINGLE_FILE=1
  -sSTACK_SIZE=512000

  "-sEXPORTED_FUNCTIONS=['_wasm_prepare_input','_wasm_get_last_error','_wasm_bruteforce_range','_wasm_get_turn_processed','_wasm_get_found_seeds','_wasm_get_found_turn','_wasm_get_input_turns','_wasm_search_dump']"
  "-sEXPORTED_RUNTIME_METHODS=['ccall','cwrap','UTF8ToString']"
)

EMCC_FLAGS+=(
  -sASSERTIONS=1
)


variants="${BRANCH_VARIANTS[${BRANCH_NAME}]:-${DEFAULT_VARIANTS}}"

branch_dir="${OUTPUT_DIR}/branches/${BRANCH_NAME}"
mkdir -p "${branch_dir}"

manifest_entries=()

while read -r line; do
  [[ -z "$line" ]] && continue

  variant="${line%%:*}"
  defines="${line#*:}"

  out_dir="${branch_dir}/${variant}"
  mkdir -p "${out_dir}"

  echo "==> Building ${BRANCH_NAME} / ${variant}"

  emcc "${SRC_FILES[@]}" \
    ${defines} \
    "${INVENTORY_FLAGS[@]}" "${EMCC_FLAGS[@]}" \
    -o "${out_dir}/emulator.js"

  manifest_entries+=(
    "{\"id\":\"${variant}\",\"label\":\"${variant}\",\"branch\":\"${BRANCH_NAME}\",\"module\":\"branches/${BRANCH_NAME}/${variant}/emulator.js\",\"defaultThreads\":4}"
  )
done <<< "${variants}"

manifest_path="${branch_dir}/manifest.json"
if [[ ${#manifest_entries[@]} -eq 0 ]]; then
  echo "[]" > "${manifest_path}"
else
  printf "[%s]\n" "$(IFS=,; echo "${manifest_entries[*]}")" > "${manifest_path}"
fi

echo "Manifest written: ${manifest_path}"
