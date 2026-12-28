/*
  worker.js
  - Emscripten SINGLE_FILE 前提
  - module.js は Document 側で fetch し、文字列として渡す
  - worker からのネットワークリクエストは発生しない
*/

// One worker owns one partition. Each prepare adds a build for that partition.
const moduleCache = new Map();

/**
 * Emscripten module をコード文字列から初期化する
 */
function loadModuleFromSource(jsText, key) {
  if (moduleCache.has(key)) return moduleCache.get(key).ready;

  const entry = {label: key.split("/").at(-2), prepared: false};
  entry.ready = new Promise(resolve => {
    const Module = entry.Module = {
      onRuntimeInitialized() { resolve(Module); },
      print(line) {
        // The paired builds print each hit but return only singleton seeds.
        if (entry.hits && /^\d+$/.test(line)) entry.hits.push(BigInt(line));
        else console.log(line);
      }
    };
    // Scope each SINGLE_FILE build separately so its WASM globals cannot collide.
    new Function("Module", jsText)(Module);
  });
  moduleCache.set(key, entry);
  return entry.ready;
}

// Odd-width [start, end) windows, one per predicted frame. Probe equal
// distances together so a tie never depends on the frame or module order.
function* nearestSeeds(windows) {
  const radius = (windows[0][1] - windows[0][0]) / 2n;
  for (let distance = 0n; distance <= radius; distance++) {
    for (const [start] of windows) {
      const center = start + radius;
      yield [center - distance, center - distance + 1n, distance];
      if (distance) yield [center + distance, center + distance + 1n, distance];
    }
  }
}

self.onmessage = async (event) => {
  const {
    id,
    type,
    moduleKey: key,
    moduleSource,
    input,
    resultIndex,
    startSeed,
    endSeed,
    seedWindows,
    nearest,
    seed,
    numThreads,
    dropbug
  } = event.data;

  try {
    // load / prepare のどちらでも Module を初期化
    if (type === "load") {
      await loadModuleFromSource(moduleSource, key);
      self.postMessage({ id, type: "loaded" });
      return;
    }

    const Module = await loadModuleFromSource(moduleSource, key);

    if (type === "prepare") {
      const count = Module.ccall(
          "wasm_prepare_input",
          "number",
          ["string"],
          [input || ""]
      );
      moduleCache.get(key).prepared = count > 0;

      let error = "";
      if (!count) {
        error = Module.ccall("wasm_get_last_error", "string", [], []);
      }

      self.postMessage({
        id,
        type: "prepared",
        count,
        error
      });
      return;
    }

    const modules = [...moduleCache.values()].filter(entry => entry.prepared);
    if (type === "bruteforce") {
      const startTime = performance.now();

      // Each WASM call resets both counters. An empty window list means
      // this worker's partition contains no candidates, not a full scan.
      let seedResult = 0n;
      let turns = 0n;
      let found = 0;
      for (const entry of modules) entry.match = null;
      const windows = seedWindows ?? [[BigInt(startSeed), BigInt(endSeed)]];
      const probes = nearest && windows.length ? nearestSeeds(windows) : windows;
      let bestDistance;
      for (const [start, end, distance] of probes) {
        if (nearest && found && distance !== bestDistance) break;
        bestDistance = distance;
        const seeds = modules.length > 1 ? new Set() : null;
        for (const entry of modules) {
          const {Module} = entry;
          if (seeds) entry.hits = [];
          const hit = Module._wasm_bruteforce_range(resultIndex || 0, start, end);
          turns += BigInt(Module._wasm_get_turn_processed());
          const count = Module._wasm_get_found_seeds();
          if (hit) {
            // The next phase window resets WASM's match, even on a miss.
            entry.match = {
              foundTurn: Module._wasm_get_found_turn?.() ?? 0,
              inputTurns: Module._wasm_get_input_turns?.(resultIndex || 0) ?? 0
            };
            seedResult = hit;
          }
          if (seeds && hit) seeds.add(hit);
          else if (seeds && count && entry.hits.length === count) {
            for (const value of entry.hits) seeds.add(value);
          } else {
            found += count;
          }
          entry.hits = null;
        }
        if (seeds) found += seeds.size;
      }

      const elapsedMs = Math.max(
          1,
          Math.round(performance.now() - startTime)
      );

      self.postMessage({
        id,
        type: "bruteforce-done",
        seed: found === 1 && seedResult ? seedResult.toString() : "",
        found,
        distance: nearest && found ? Number(bestDistance) : undefined,
        matches: found === 1 ? modules.map(entry => entry.match).filter(Boolean) : [],
        turns: turns.toString(),
        elapsedMs
      });
      return;
    }

    if (type === "search") {
      const startTime = performance.now();
      let turns = 0n;
      const outputs = [];
      for (const {Module, match, label} of modules) {
        if (modules.length > 1 && !match) continue;
        if (match && match.foundTurn > match.inputTurns) continue;
        const dump = flag => Module.UTF8ToString(Module._wasm_search_dump(
            resultIndex || 0, BigInt(seed), numThreads || 1, flag));
        let text = dump(dropbug ? 1 : 0);
        if (modules.length > 1 && dropbug && text.startsWith("SearchRequest failed")) text = dump(0);
        turns += BigInt(Module._wasm_get_turn_processed());
        outputs.push(modules.length > 1 ? `=== ${label} ===\n${text}` : text);
      }
      const output = outputs.join("\n\n");

      const elapsedMs = Math.max(
          1,
          Math.round(performance.now() - startTime)
      );

      self.postMessage({
        id,
        type: "search-done",
        output,
        turns: turns.toString(),
        elapsedMs
      });
      return;
    }

  } catch (err) {
    console.error("worker task failed:", err);
    self.postMessage({
      id,
      type: "error",
      message: String(err)
    });
  }
};
