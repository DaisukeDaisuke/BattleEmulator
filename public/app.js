const ui = {
    emulatorSelect: document.getElementById("emulatorSelect"),
    emulatorMeta: document.getElementById("emulatorMeta"),
    emulatorStatus: document.getElementById("emulatorStatus"),
    offsetSeconds: document.getElementById("offsetSeconds"),
    searchRangeSeconds: document.getElementById("searchRangeSeconds"),
    phaseMode: document.getElementById("phaseMode"),
    phaseFallback: document.getElementById("phaseFallback"),
    advancedPhase: document.getElementById("advancedPhase"),
    seedPhase: document.getElementById("seedPhase"),
    threads: document.getElementById("threads"),
    actionInput: document.getElementById("actionInput"),
    runButton: document.getElementById("runButton"),
    autoTimerPreview: document.getElementById("autoTimerPreview"),
    autoTimerStatus: document.getElementById("autoTimerStatus"),
    autoTimerStartButton: document.getElementById("autoTimerStartButton"),
    autoTimerUseButton: document.getElementById("autoTimerUseButton"),
    autoTimerFractionField: document.getElementById("autoTimerFractionField"),
    autoTimerFractionInput: document.getElementById("autoTimerFractionInput"),
    autoTimerResetButton: document.getElementById("autoTimerResetButton"),
    seedHex: document.getElementById("seedHex"),
    seedSpeed: document.getElementById("seedSpeed"),
    seedElapsed: document.getElementById("seedElapsed"),
    seedDrift: document.getElementById("seedDrift"),
    seedState: document.getElementById("seedState"),
    dumpOutput: document.getElementById("dumpOutput"),
    logOutput: document.getElementById("logOutput"),
    shortcutList: document.querySelector(".shortcut-list"),
    themeSelect: document.getElementById("themeSelect"),
    langSelect: document.getElementById("langSelect"),
    preloadToggle: document.getElementById("preloadToggle"),
    memoTableBody: document.getElementById("memoTableBody"),
    memoRowTemplate: document.getElementById("memoRowTemplate"),
    memoEmpty: document.getElementById("memoEmpty"),
    memoScroll: document.getElementById("memoScroll"),
    memoCopyMarkdown: document.getElementById("memoCopyMarkdown"),
    memoCopyCsv: document.getElementById("memoCopyCsv"),
    visionConnectButton: document.getElementById("visionConnectButton"),
    visionApplyFormatButton: document.getElementById("visionApplyFormatButton"),
    visionstage: document.getElementById("visionstage")
};

const MULTI_VARIANT_BRANCHES = new Set([
    "burudoga_v9_new_arugo", "zilyadama_new_arugo", "nusisama1_v2_new_arugo", "gilyumei2_new_arugo",
    "gaikotu_new_arugo"
]);
const DEFAULT_OFFSET_SECONDS = 0;
const DEFAULT_SEARCH_RANGE_SECONDS = 1.5;
const PHASE_MODE_STORAGE_KEY = "dq9BilyoumaPhaseMode";
const PHASE_FALLBACK_STORAGE_KEY = "dq9BilyoumaPhaseFallback";
const ADVANCED_PHASE_STORAGE_KEY = "dq9BilyoumaAdvancedPhase";
// 560190 / 64 = 280095 / 32 ticks per DS display frame. Keep both parities.
const FRAME_TICKS_32 = 280095n;
// A valid follow-up can be 26 ticks from its predicted frame center.
const ADVANCED_RADIUS = 32n;
const INITIAL_PHASE = {center32: -40n * 32n, radius: 32n};
const SLIME_BRANCH = "slime_new_arugo";
const HAGURE_BRANCH = "hagure_new_arugo";
const BURUDOGA_BRANCH = "burudoga_v9_new_arugo";
// 通常戦闘：メタルスライム単体の録画から推定した +264.46875 ±32 tick。
// がいこつ・はぐれメタルにも同じ帯を使う。
const NORMAL_BATTLE_PHASE = {center32: 264n * 32n + 15n, radius: 32n};
const DISTINCT_PHASES = new Map([
    [SLIME_BRANCH, {center32: -4040n * 32n, radius: 48n}],
    ["gaikotu_new_arugo", NORMAL_BATTLE_PHASE],
    ["gaikotu_pair_new_arugo", NORMAL_BATTLE_PHASE],
    ["metaru_new_arugo", NORMAL_BATTLE_PHASE],
    [HAGURE_BRANCH, NORMAL_BATTLE_PHASE]
]);
// Check the predicted frame and its two neighbors, as in ordinary advanced prediction.
const PREDICTED_FRAME_RADIUS = 1n;
const SHORTCUT_STORAGE_KEY = "dq9ButtonShortcutsV3";
const POINTER_COOLDOWN_MS = 400;
const AUTO_TIMER_MAX_SECONDS = 30 * 60 * 60;
const AUTO_TIMER_CORRECTION_LIMIT_MS = 5 * 60 * 1000;
const AUTO_TIMER_FRACTION_SCALE = 10000;//これはUI表示上の精度
const SEED_MEMO_STORAGE_KEY = "dq9SeedMemoList";
const SEED_MEMO_LIMIT = 1000;
const MEMO_WINDOW_MS = 10 * 60 * 1000;
const DS_TIMER_CLOCK_HZ = 33513982n; // 重要定数、変更するな
const DS_TIMER_PRESCALER = 64n; //重要定数、変更するな
const MICROSECONDS_PER_SECOND = 1_000_000n;
const SHORTCUT_MODIFIER_CODES = new Set([
    "ShiftLeft",
    "ShiftRight",
    "ControlLeft",
    "ControlRight",
    "AltLeft",
    "AltRight",
    "MetaLeft",
    "MetaRight"
]);
const SHORTCUT_FOCUS_TARGETS = new Set([
    "actionInput",
    "dumpOutput",
    "visionstage",
]);

const state = {
    emulators: [],
    active: null,
    searchAllVariants: false,
    searchController: null,
    get running() { return this.searchController !== null; },
    pendingSearch: null,
    searchWindow: null,
    visionSearch: null,
    lang: document.documentElement.dataset.lang || "ja",
    theme: document.documentElement.dataset.theme || "lightSepia",
    emulatorStatusKey: "idle",
    seedStatus: {text: "waiting"},
    preload: localStorage.getItem("dq9Preload") !== "0",
    offsetSeconds: DEFAULT_OFFSET_SECONDS,
    searchRangeSeconds: DEFAULT_SEARCH_RANGE_SECONDS,
    preloadQueue: Promise.resolve(),
    moduleCache: new Map(),
    workerScriptText: "",
    workerBlobUrl: "",
    memoList: [],
    urlOverrides: null,
    urlOverridesAppliedNonEmu: false,
    urlOverridesAppliedEmu: false,
    autoTimerAnchor: null,
    autoTimerTickHandle: null,
    autoTimerAppliedPrefix: "",
    autoTimerLastUse: null,
    autoTimerFractionHideHandle: null,
    autoTimerFractionSourceTimeText: "",
    autoTimerCorrectionCount: 0,
    autoTimerBases: new Map(),
    normalTimerBases: new Map(),
    phaseBase: null,
    shortcutBindings: {},
    shortcutCaptureTarget: "",
    shortcutPointerInsideWindow: true
};

const logLines = [];
const SEARCH_RANGE_SECONDS_PATTERN = /^(?:0\.(?:0[1-9]|[1-9]\d?)|(?:[1-9]|1[0-4])(?:\.\d{1,2})?|15(?:\.0{1,2})?)$/;
const SEARCH_RANGE_SECONDS_PARTIAL_PATTERN = /^(?:|0|0\.|0\.\d{0,2}|[1-9](?:\.\d{0,2})?|1[0-4](?:\.\d{0,2})?|15(?:\.0{0,2})?)$/;

function getDictionary() {
    const config = window.APP_CONFIG || {};
    return config.i18n ? config.i18n[state.lang] : null;
}

function t(key, fallback) {
    const dict = getDictionary();
    if (dict && dict[key]) {
        return dict[key];
    }
    return fallback;
}

function pad2(value) {
    return String(value).padStart(2, "0");
}

function formatInputTime(parsed) {
    return `${pad2(parsed.hours)}:${pad2(parsed.minutes)}:${pad2(parsed.seconds)}`;
}

function formatTimerPreview(totalSeconds) {
    if (!Number.isFinite(totalSeconds) || totalSeconds < 0) {
        return "--:--:--";
    }
    const clamped = Math.min(AUTO_TIMER_MAX_SECONDS, Math.floor(totalSeconds));
    const hours = Math.floor(clamped / 3600);
    const minutes = Math.floor((clamped % 3600) / 60);
    const seconds = clamped % 60;
    return `${pad2(hours)}:${pad2(minutes)}:${pad2(seconds)}`;
}

function formatActionTime(totalSeconds) {
    const clamped = Math.max(0, Math.min(AUTO_TIMER_MAX_SECONDS, Math.floor(totalSeconds)));
    const hours = Math.floor(clamped / 3600);
    const minutes = Math.floor((clamped % 3600) / 60);
    const seconds = clamped % 60;
    return `${hours} ${minutes} ${seconds}`;
}

function formatFractionDigits(value) {
    return String(value).padStart(4, "0");
}

function formatMemoFractionDigits(value) {
    const digits = normalizeFractionDigits(value);
    if (digits === null || digits === 0) {
        return "0";
    }
    return formatFractionDigits(digits);
}

function formatSearchRangeSeconds(value) {
    if (!Number.isFinite(value)) {
        return String(DEFAULT_SEARCH_RANGE_SECONDS);
    }
    return value.toFixed(2).replace(/\.?0+$/, "");
}

function normalizeFractionDigits(value) {
    if (value === null || value === undefined || value === "") {
        return null;
    }
    const numeric = Number.parseInt(String(value), 10);
    if (!Number.isFinite(numeric)) {
        return null;
    }
    return Math.max(0, Math.min(AUTO_TIMER_FRACTION_SCALE - 1, numeric));
}

function splitPreciseSeconds(totalSeconds) {
    const safeSeconds = Math.max(0, Number.isFinite(totalSeconds) ? totalSeconds : 0);
    const totalUnits = Math.floor((safeSeconds + 1e-9) * AUTO_TIMER_FRACTION_SCALE);
    const wholeSeconds = Math.floor(totalUnits / AUTO_TIMER_FRACTION_SCALE);
    const fraction = totalUnits % AUTO_TIMER_FRACTION_SCALE;
    return {
        wholeSeconds,
        fraction
    };
}

function splitScaledTimeUnits(totalUnits) {
    const scale = BigInt(AUTO_TIMER_FRACTION_SCALE);
    const safeUnits = totalUnits < 0n ? 0n : totalUnits;
    return {
        wholeSeconds: Number(safeUnits / scale),
        fraction: Number(safeUnits % scale)
    };
}

function parsedToTotalSeconds(parsed) {
    if (!parsed) {
        return 0;
    }
    return parsed.hours * 3600 + parsed.minutes * 60 + parsed.seconds;
}

function getAutoTimerFractionDigits() {
    return normalizeFractionDigits(ui.autoTimerFractionInput ? ui.autoTimerFractionInput.value : "");
}

function clearAutoTimerFractionHideTimer() {
    if (state.autoTimerFractionHideHandle !== null) {
        clearTimeout(state.autoTimerFractionHideHandle);
        state.autoTimerFractionHideHandle = null;
    }
}

function updateAutoTimerFractionVisibility() {
    if (!ui.autoTimerFractionField) {
        return;
    }
    ui.autoTimerFractionField.classList.remove("is-hidden");
    if (ui.autoTimerFractionInput) {
        ui.autoTimerFractionInput.disabled = false;
    }
}

function setAutoTimerFractionDigits(value, timeText = "") {
    if (!ui.autoTimerFractionInput) {
        return;
    }
    const digits = normalizeFractionDigits(value);
    ui.autoTimerFractionInput.value = digits === null || digits === 0 ? "" : formatFractionDigits(digits);
    // An exact .0000 capture must not inherit a nonzero fraction from a memo.
    state.autoTimerFractionSourceTimeText = digits === null ? "" : timeText;
    updateAutoTimerFractionVisibility();
}

function restartAutoTimerFractionHideTimer() {
    clearAutoTimerFractionHideTimer();
}

function extractInputTimeText(text) {
    const tokens = String(text || "").trim().split(/\s+/).filter(Boolean);
    if (tokens[0] === "b") {
        tokens.shift();
    }
    if (tokens.length < 3) {
        return "";
    }
    return tokens.slice(0, 3).join(" ");
}

function formatDatePartsUTC(date) {
    const year = date.getUTCFullYear();
    const month = pad2(date.getUTCMonth() + 1);
    const day = pad2(date.getUTCDate());
    const hours = pad2(date.getUTCHours());
    const minutes = pad2(date.getUTCMinutes());
    const seconds = pad2(date.getUTCSeconds());
    return `${year}-${month}-${day} ${hours}:${minutes}:${seconds}`;
}

function formatRealTimeDisplay(savedAt) {
    if (!savedAt) {
        return "-";
    }
    const base = new Date(savedAt);
    if (Number.isNaN(base.getTime())) {
        return "-";
    }
    if (state.lang === "ja") {
        const jstDate = new Date(base.getTime() + 9 * 60 * 60 * 1000);
        return `${formatDatePartsUTC(jstDate)} JST`;
    }
    return `${formatDatePartsUTC(base)} UTC`;
}

function findMemoFractionDigitsForInput(inputText) {
    const normalizedInput = String(inputText || "").trim();
    const timeText = extractInputTimeText(normalizedInput);
    if (!timeText || !state.memoList.length) {
        return null;
    }
    const entry = state.memoList.find((item) => item.input === normalizedInput) ||
        state.memoList.find((item) => item.timeText === timeText);
    if (!entry) {
        return null;
    }
    const digits = normalizeFractionDigits(entry.fractionDigits);
    return digits === null ? 0 : digits;
}

function restoreAutoTimerFractionForInput(inputText) {
    const timeText = extractInputTimeText(inputText);
    if (!timeText) {
        setAutoTimerFractionDigits(null, "");
        return;
    }
    if (state.autoTimerFractionSourceTimeText === timeText) {
        return;
    }
    const digits = findMemoFractionDigitsForInput(inputText);
    if (digits !== null && digits > 0) {
        setAutoTimerFractionDigits(digits, timeText);
        return;
    }
    setAutoTimerFractionDigits(null, "");
}

function sameMemoWindow(entry, seed, now) {
    if (!entry || entry.seed !== seed) return false;
    const age = now - Date.parse(entry.savedAt);
    return age >= 0 && age < MEMO_WINDOW_MS;
}

function loadSeedMemos() {
    const stored = localStorage.getItem(SEED_MEMO_STORAGE_KEY);
    if (!stored) {
        return [];
    }
    try {
        const parsed = JSON.parse(stored);
        if (!Array.isArray(parsed)) return [];
        // Legacy rows were keyed by input. Group oldest first so later edits
        // never extend the ten-minute window from the first observation.
        const bySeed = new Map();
        const rows = [];
        for (const entry of parsed.reverse()) {
            if (/^\d+$/.test(entry.seed)) {
                entry.seed = BigInt(entry.seed).toString();
                entry.matchType ??= "full";
                const previous = bySeed.get(entry.seed);
                if (sameMemoWindow(previous, entry.seed, Date.parse(entry.savedAt))) {
                    const notes = [...new Set([previous.memo, entry.memo].filter(Boolean))];
                    Object.assign(previous, entry, {
                        id: previous.id, savedAt: previous.savedAt, memo: notes.join(" / "),
                        autoTimerInternalSec: entry.autoTimerInternalSec ?? previous.autoTimerInternalSec
                    });
                    continue;
                }
                bySeed.set(entry.seed, entry);
            }
            rows.push(entry);
        }
        return rows.reverse();
    } catch (err) {
        console.error("seed memo load failed:", err);
        return [];
    }
}

function saveSeedMemos(list) {
    try {
        localStorage.setItem(SEED_MEMO_STORAGE_KEY, JSON.stringify(list));
    } catch (err) {
        appendLog(`seed memo save failed: ${err.message}`);
    }
}

function buildOverrideUrl(entry) {
    const url = new URL(window.location.href);
    url.search = "";
    url.searchParams.set("emu", entry.emulatorLabel);
    url.searchParams.set("offset", String(entry.offsetSeconds));
    url.searchParams.set("range", String(entry.searchRangeSeconds));
    url.searchParams.set("input", entry.input);
    if (entry.fractionDigits > 0) {
        url.searchParams.set("fraction", String(entry.fractionDigits));
    }
    // Diagnostic only. The URL loader still uses input, not the later OCR command.
    if (entry.visionInput) url.searchParams.set("vision", entry.visionInput);
    return url.toString();
}

function copyText(text) {
    if (!text) {
        return;
    }
    if (navigator.clipboard && navigator.clipboard.writeText) {
        navigator.clipboard.writeText(text).catch((err) => {
            console.error("clipboard write failed:", err);
        });
        return;
    }
    const temp = document.createElement("textarea");
    temp.value = text;
    temp.style.position = "fixed";
    temp.style.opacity = "0";
    document.body.appendChild(temp);
    temp.focus();
    temp.select();
    try {
        document.execCommand("copy");
    } catch (err) {
        console.error("fallback copy failed:", err);
    }
    document.body.removeChild(temp);
}

function appendLog(line) {
    const timestamp = new Date().toLocaleTimeString();
    logLines.push(`[${timestamp}] ${line}`);
    ui.logOutput.value = logLines.join("\n");
    ui.logOutput.scrollTop = ui.logOutput.scrollHeight;
}

function setSeedState(text, count) {
    state.seedStatus = {text, count};
    const label = t(text, text);
    if (typeof count === "number") {
        ui.seedState.textContent = `${label} (${count})`;
    } else {
        ui.seedState.textContent = label;
    }
}

function renderSeedMemos(list) {
    if (!ui.memoTableBody || !ui.memoEmpty || !ui.memoScroll || !ui.memoRowTemplate) {
        return;
    }
    ui.memoTableBody.innerHTML = "";
    if (!list.length) {
        ui.memoEmpty.hidden = false;
        ui.memoScroll.hidden = true;
        return;
    }
    ui.memoEmpty.hidden = true;
    ui.memoScroll.hidden = false;

    list.forEach((entry) => {
        entry.memo = entry.memo || "";
        entry.seed = entry.seed ?? "";
        entry.fractionDigits = normalizeFractionDigits(entry.fractionDigits) || 0;
        const row = ui.memoRowTemplate.content.firstElementChild.cloneNode(true);
        row.querySelector("[data-memo-field='seed']").textContent = entry.seed;
        row.querySelector("[data-memo-field='match']").textContent = entry.matchType ? t(`memoMatch_${entry.matchType}`, entry.matchType) : "-";
        row.querySelector("[data-memo-field='phase']").textContent = memoPhase(entry) || "-";
        const timerButton = row.querySelector("[data-memo-field='internal-timer']");
        const timerText = formatInternalTimer(entry.autoTimerInternalSec);
        timerButton.textContent = timerText || "-";
        timerButton.disabled = !timerText;
        timerButton.title = t("memoCopyTimer", "Copy raw auto timer (s)");
        row.querySelector("[data-memo-field='time']").textContent = entry.timeText;
        row.querySelector("[data-memo-field='fraction']").textContent = formatMemoFractionDigits(entry.fractionDigits);
        row.querySelector("[data-memo-field='real']").textContent = formatRealTimeDisplay(entry.savedAt);
        row.querySelector("[data-memo-field='emu']").textContent = entry.emulatorLabel;
        row.querySelector("[data-memo-field='offset']").textContent = String(entry.offsetSeconds);
        row.querySelector("[data-memo-field='range']").textContent = String(entry.searchRangeSeconds);
        row.querySelector("[data-memo-field='drift']").textContent = entry.driftText || "-";

        const inputText = row.querySelector("[data-memo-field='input-text']");
        inputText.textContent = entry.input;
        inputText.title = entry.input;
        const copyInput = row.querySelector("[data-memo-field='copy-input']");
        copyInput.href = "#";
        copyInput.className = "memo-copy";
        copyInput.dataset.copyInput = entry.id;
        copyInput.textContent = t("memoCopyInput", "Copy input");

        const noteInput = row.querySelector("[data-memo-field='note']");
        noteInput.value = entry.memo;
        noteInput.dataset.memoId = entry.id;

        const copyUrl = row.querySelector("[data-memo-field='copy-url']");
        copyUrl.href = buildOverrideUrl(entry);
        copyUrl.className = "memo-link";
        copyUrl.dataset.copyUrl = entry.id;
        copyUrl.textContent = t("memoCopyUrl", "Copy URL");
        ui.memoTableBody.appendChild(row);
    });
}

window.freezeVisionMemo = () => {
    const battle = state.visionSearch;
    // The seed search may still be running when the last action is recognized.
    if (battle) battle.finalVisionInput ??= battle.command;
};

function updateVisionMemo(battle) {
    if (!battle.memoId || battle.finalVisionInput !== undefined) return;
    const entry = state.memoList.find(item => item.id === battle.memoId);
    if (!entry || entry.visionInput === battle.command) return;
    entry.visionInput = battle.command;
    saveSeedMemos(state.memoList);
    const link = ui.memoTableBody?.querySelector(`[data-copy-url="${CSS.escape(entry.id)}"]`);
    if (link) link.href = buildOverrideUrl(entry);
}

function recordSeedMemo(seed, matchType, parsed, input, preciseTimeUnits, autoTimerInternalSec, battle) {
    const now = Date.now();
    const seedText = seed.toString();
    const index = state.memoList.findIndex(item => sameMemoWindow(item, seedText, now));
    const previous = state.memoList[index];
    const id = previous?.id ?? `${seedText}:${now}`;
    if (battle) battle.memoId = id;
    // Re-checking with the filter on must not downgrade a full-range hit.
    if (previous?.matchType === "full" && matchType !== "full") {
        if (battle) updateVisionMemo(battle);
        return;
    }
    const entry = {
        id, seed: seedText, matchType, input,
        visionInput: battle?.finalVisionInput ?? battle?.command ?? previous?.visionInput,
        memo: previous?.memo || "",
        autoTimerInternalSec: autoTimerInternalSec ?? previous?.autoTimerInternalSec,
        emulatorLabel: state.searchAllVariants ? `auto:${state.active.branch}` : state.active.label,
        timeText: formatInputTime(parsed),
        fractionDigits: splitScaledTimeUnits(preciseTimeUnits).fraction,
        driftText: computeSeedDriftText(seed, parsed, preciseTimeUnits),
        offsetSeconds: state.offsetSeconds,
        searchRangeSeconds: state.searchRangeSeconds,
        savedAt: previous?.savedAt ?? new Date(now).toISOString()
    };
    if (previous) state.memoList.splice(index, 1);
    state.memoList.unshift(entry);
    if (state.memoList.length > SEED_MEMO_LIMIT) {
        state.memoList.length = SEED_MEMO_LIMIT;
    }
    saveSeedMemos(state.memoList);
    renderSeedMemos(state.memoList);
}

// Older memos and manually typed times have no browser clock sample.
function formatInternalTimer(seconds) {
    return Number.isFinite(seconds) ? seconds.toFixed(6) : "";
}

function memoPhase(entry) {
    return /^\d+$/.test(entry.seed) ? String(Number(seedPhase32(BigInt(entry.seed))) / 32) : "";
}

const MEMO_COLUMNS = ["Seed", "AutoTimerInternalSec", "Time", "Fraction", "Real", "Emu", "Offset", "Range", "Drift", "Input", "Memo", "Match", "PhaseTicks"];

function memoExportRow(entry) {
    return [
        entry.seed ?? "",
        formatInternalTimer(entry.autoTimerInternalSec),
        entry.timeText,
        formatMemoFractionDigits(entry.fractionDigits),
        formatRealTimeDisplay(entry.savedAt),
        entry.emulatorLabel,
        entry.offsetSeconds,
        entry.searchRangeSeconds,
        entry.driftText || "-",
        entry.input.replace(/\n/g, " "),
        entry.memo || "",
        entry.matchType || "",
        memoPhase(entry)
    ];
}

function memoToMarkdown(list) {
    const header = MEMO_COLUMNS;
    const rows = list.map(memoExportRow);
    const lines = [
        `| ${header.join(" | ")} |`,
        `| ${header.map(() => "---").join(" | ")} |`,
        ...rows.map((row) => `| ${row.join(" | ")} |`)
    ];
    return lines.join("\n");
}

function memoToCsv(list) {
    const escapeField = (value) => `"${String(value).replace(/"/g, '""')}"`;
    return [MEMO_COLUMNS, ...list.map(memoExportRow)].map((row) => row.map(escapeField).join(",")).join("\n");
}

function parseUrlOverrides() {
    const url = new URL(window.location.href);
    const params = url.searchParams;
    const overrides = {};
    let changed = false;

    if (params.has("emu")) {
        const emu = params.get("emu").trim();
        if (emu) {
            overrides.emu = emu;
            params.delete("emu");
            changed = true;
        }
    }

    if (params.has("offset")) {
        const v = normalizeOffsetSeconds(params.get("offset"));
        if (v !== null) {
            overrides.offsetSeconds = v;
            params.delete("offset");
            changed = true;
        }
    }

    if (params.has("range")) {
        const v = normalizeSearchRangeSeconds(params.get("range"));
        if (v !== null) {
            overrides.searchRangeSeconds = v;
            params.delete("range");
            changed = true;
        }
    }

    if (params.has("input")) {
        const input = params.get("input").trim();
        if (input) {
            overrides.actionInput = input;
            params.delete("input");
            changed = true;
        }
    }

    if (params.has("fraction")) {
        const fractionDigits = normalizeFractionDigits(params.get("fraction"));
        if (fractionDigits !== null) {
            overrides.fractionDigits = fractionDigits;
            params.delete("fraction");
            changed = true;
        }
    }

    if (changed) {
        history.replaceState(null, "", url.toString());
    }

    return Object.keys(overrides).length ? overrides : null;
}


function selectEmulatorByLabel(label) {
    const manual = !label.startsWith("auto:");
    const index = state.emulators.findIndex(emu => (manual ? emu.label : `auto:${emu.branch}`) === label);
    if (index < 0) return false;
    setActiveEmulator(index, {manual});
    return true;
}

function findEmulatorIndexBySelector(selector) {
    if (!selector) {
        return -1;
    }

    if (typeof selector === "string") {
        return state.emulators.findIndex((emu) =>
            emu.label === selector || emu.id === selector || emu.branch === selector || emu.module === selector
        );
    }

    return state.emulators.findIndex((emu) => {
        if (selector.id && emu.id === selector.id) {
            return true;
        }
        if (selector.label && emu.label === selector.label) {
            return true;
        }
        if (selector.branch && emu.branch === selector.branch) {
            return true;
        }
        if (selector.module && emu.module === selector.module) {
            return true;
        }
        return false;
    });
}

function selectBattleEmulator(selector) {
    const index = findEmulatorIndexBySelector(selector);
    if (index < 0) {
        return false;
    }

    // OCR identifies the boss, not a loadout. Keep any choice for this boss.
    if (state.emulators[index].branch !== state.active?.branch) setActiveEmulator(index);
    return true;
}

window.selectVisionBattleEmulator = selectBattleEmulator;
window.getVisionBattleEmulator = () => state.active;

function applyUrlOverrides(applyEmu) {
    const overrides = state.urlOverrides;
    if (!overrides) {
        return;
    }
    if (!state.urlOverridesAppliedNonEmu) {
        if (typeof overrides.offsetSeconds === "number") {
            setOffsetSeconds(overrides.offsetSeconds);
        }
        if (typeof overrides.searchRangeSeconds === "number") {
            setSearchRangeSeconds(overrides.searchRangeSeconds);
        }
        if (overrides.actionInput && ui.actionInput) {
            ui.actionInput.value = overrides.actionInput;
            if (typeof overrides.fractionDigits === "number" && ui.autoTimerFractionInput) {
                setAutoTimerFractionDigits(
                    overrides.fractionDigits,
                    extractInputTimeText(overrides.actionInput)
                );
            } else {
                restoreAutoTimerFractionForInput(overrides.actionInput);
            }
        } else if (typeof overrides.fractionDigits === "number" && ui.autoTimerFractionInput) {
            setAutoTimerFractionDigits(overrides.fractionDigits, "");
        }
        state.urlOverridesAppliedNonEmu = true;
    }
    if (applyEmu && overrides.emu && !state.urlOverridesAppliedEmu) {
        state.urlOverridesAppliedEmu = selectEmulatorByLabel(overrides.emu);
    }
}

function formatScaledSeconds(scaledValue, scale) {
    const digits = scale.toString().length - 1;
    const sign = scaledValue < 0n ? "-" : "";
    const absValue = scaledValue < 0n ? -scaledValue : scaledValue;
    const whole = absValue / scale;
    const fraction = absValue % scale;
    return `${sign}${whole.toString()}.${fraction.toString().padStart(digits, "0")}`;
}

function dividePositiveBigIntRounded(numerator, denominator) {
    return (numerator + denominator / 2n) / denominator;
}

function divideBigIntByPositiveRounded(numerator, denominator) {
    const quotient = numerator / denominator;
    const remainder = numerator % denominator;
    if (numerator >= 0n) {
        return remainder * 2n >= denominator ? quotient + 1n : quotient;
    }
    return (-remainder) * 2n > denominator ? quotient - 1n : quotient;
}

function scaledTimeUnitsToSeconds(timeUnits) {
    return Number(timeUnits) / AUTO_TIMER_FRACTION_SCALE;
}

function computeSeedTimeUnits(seed) {
    return dividePositiveBigIntRounded(
        seed * BigInt(AUTO_TIMER_FRACTION_SCALE) * DS_TIMER_PRESCALER,
        DS_TIMER_CLOCK_HZ
    );
}

function computeSeedDriftText(seed, parsed, preciseTimeUnits = null) {
    // Keep every DS tick (~1.91 µs). Only round the final signed difference,
    // not the seed time to the timer input's four decimal places.
    const inputScale = BigInt(AUTO_TIMER_FRACTION_SCALE);
    const displayScale = MICROSECONDS_PER_SECOND;
    const time = preciseTimeUnits ?? BigInt(parsedToTotalSeconds(parsed)) * inputScale;
    const elapsed = time - offsetSecondsToTimeUnits(state.offsetSeconds);
    const numerator = elapsed * DS_TIMER_CLOCK_HZ - seed * DS_TIMER_PRESCALER * inputScale;
    const driftUs = divideBigIntByPositiveRounded(numerator * displayScale, inputScale * DS_TIMER_CLOCK_HZ);
    return formatScaledSeconds(driftUs, displayScale);
}

function seedPhase32(seed) {
    const half = FRAME_TICKS_32 / 2n;
    return (seed * 32n + half) % FRAME_TICKS_32 - half;
}

function setSeedValues(seedText, parsedTime, preciseTimeUnits = null) {
    if (!seedText) {
        ui.seedHex.textContent = "-";
        ui.seedSpeed.textContent = "-";
        ui.seedElapsed.textContent = "-";
        ui.seedDrift.textContent = "-";
        ui.seedPhase.textContent = "-";
        return;
    }
    const seed = BigInt(seedText);
    ui.seedHex.textContent = `0x${seed.toString(16)}`;
    const phase = seedPhase32(seed);
    ui.seedPhase.textContent = `${phase > 0n ? "+" : ""}${Number(phase) / 32}`;
    ui.seedDrift.textContent = parsedTime ? computeSeedDriftText(seed, parsedTime, preciseTimeUnits) : "-";
}

function clearOutputs() {
    ui.dumpOutput.value = "";
    setSeedValues("");
    setSeedState("waiting");
}

function parseIntValue(el) {
    const value = Number.parseInt(el.value, 10);
    return Number.isFinite(value) ? value : 0;
}

function normalizeOffsetSeconds(value) {
    if (value === null || value === undefined || String(value).trim() === "") {
        return DEFAULT_OFFSET_SECONDS;
    }
    const parsed = Number(value);
    if (!Number.isFinite(parsed) || parsed < 0) {
        return DEFAULT_OFFSET_SECONDS;
    }
    return Math.round(parsed * AUTO_TIMER_FRACTION_SCALE) / AUTO_TIMER_FRACTION_SCALE;
}

function offsetSecondsToTimeUnits(value) {
    return BigInt(Math.round(normalizeOffsetSeconds(value) * AUTO_TIMER_FRACTION_SCALE));
}

function normalizeSearchRangeSeconds(value) {
    const text = String(value ?? "").trim();
    if (!SEARCH_RANGE_SECONDS_PATTERN.test(text)) {
        return DEFAULT_SEARCH_RANGE_SECONDS;
    }
    const parsed = Number(text);
    if (!Number.isFinite(parsed)) {
        return DEFAULT_SEARCH_RANGE_SECONDS;
    }
    return parsed;
}

function setOffsetSeconds(value) {
    const normalized = normalizeOffsetSeconds(value);
    state.offsetSeconds = normalized;
    if (ui.offsetSeconds) {
        ui.offsetSeconds.value = String(normalized);
    }
    if (
        state.autoTimerAnchor &&
        state.autoTimerAppliedPrefix &&
        ui.actionInput &&
        ui.actionInput.value.startsWith(state.autoTimerAppliedPrefix)
    ) {
        const appliedSeconds = computeAutoTimerAppliedSeconds();
        if (appliedSeconds !== null) {
            const isConsoleCommand = ui.actionInput.value.startsWith("b ");
            const suffix = ui.actionInput.value.slice(state.autoTimerAppliedPrefix.length);
            const timeText = formatActionTime(appliedSeconds);
            ui.actionInput.value = isConsoleCommand
                ? `b ${timeText} ${suffix}`
                : `${timeText}${suffix}`;
            state.autoTimerAppliedPrefix = `${isConsoleCommand ? "b " : ""}${timeText} `;
            if (state.autoTimerLastUse) {
                state.autoTimerLastUse.timeText = timeText;
            }
            if (state.autoTimerFractionSourceTimeText) {
                state.autoTimerFractionSourceTimeText = timeText;
            }
        }
    }
    updateAutoTimerPreview();
}

function setSearchRangeSeconds(value) {
    const normalized = normalizeSearchRangeSeconds(value);
    state.searchRangeSeconds = normalized;
    if (ui.searchRangeSeconds) {
        ui.searchRangeSeconds.value = formatSearchRangeSeconds(normalized);
    }
}

function getShortcutRows() {
    return Array.from(document.querySelectorAll(".shortcut-row[data-shortcut-target]"));
}

function parseShortcutBinding(value) {
    if (!value) {
        return null;
    }
    const parts = String(value).split("+").map((part) => part.trim()).filter(Boolean);
    if (!parts.length) {
        return null;
    }
    const binding = {
        ctrlKey: false,
        altKey: false,
        shiftKey: false,
        metaKey: false,
        code: ""
    };
    parts.forEach((part) => {
        if (part === "Ctrl") {
            binding.ctrlKey = true;
        } else if (part === "Alt") {
            binding.altKey = true;
        } else if (part === "Shift") {
            binding.shiftKey = true;
        } else if (part === "Meta") {
            binding.metaKey = true;
        } else if (!binding.code) {
            binding.code = part;
        }
    });
    if (!binding.code || SHORTCUT_MODIFIER_CODES.has(binding.code) || binding.code === "ControlLeft") {
        return null;
    }
    return binding;
}

function serializeShortcutBinding(binding) {
    if (!binding || !binding.code) {
        return "";
    }
    const parts = [];
    if (binding.ctrlKey) {
        parts.push("Ctrl");
    }
    if (binding.altKey) {
        parts.push("Alt");
    }
    if (binding.shiftKey) {
        parts.push("Shift");
    }
    if (binding.metaKey) {
        parts.push("Meta");
    }
    parts.push(binding.code);
    return parts.join("+");
}

function loadShortcutBindings() {
    let stored = {};
    try {
        stored = JSON.parse(localStorage.getItem(SHORTCUT_STORAGE_KEY) || "{}");
    } catch (err) {
        console.error("shortcut binding load failed:", err);
        stored = {};
    }
    const bindings = {};
    getShortcutRows().forEach((row) => {
        const target = row.dataset.shortcutTarget;
        const parsed = parseShortcutBinding(stored?.[target]);
        if (target && parsed) {
            bindings[target] = parsed;
        }
    });
    return bindings;
}

function saveShortcutBindings() {
    const serialized = {};
    getShortcutRows().forEach((row) => {
        const target = row.dataset.shortcutTarget;
        if (!target) {
            return;
        }
        serialized[target] = serializeShortcutBinding(state.shortcutBindings[target]);
    });
    localStorage.setItem(SHORTCUT_STORAGE_KEY, JSON.stringify(serialized));
}

function formatShortcutCode(code) {
    if (/^Key[A-Z]$/.test(code)) {
        return code.slice(3);
    }
    if (/^Digit[0-9]$/.test(code)) {
        return code.slice(5);
    }
    if (/^Numpad[0-9]$/.test(code)) {
        return `Num ${code.slice(6)}`;
    }
    const namedCodes = {
        Backquote: "`",
        Minus: "-",
        Equal: "=",
        BracketLeft: "[",
        BracketRight: "]",
        Backslash: "\\",
        Semicolon: ";",
        Quote: "'",
        Comma: ",",
        Period: ".",
        Slash: "/",
        Space: "Space",
        Enter: "Enter",
        Escape: "Esc",
        Tab: "Tab",
        Backspace: "Backspace",
        Delete: "Delete",
        Insert: "Insert",
        Home: "Home",
        End: "End",
        PageUp: "PageUp",
        PageDown: "PageDown",
        ArrowUp: "Up",
        ArrowDown: "Down",
        ArrowLeft: "Left",
        ArrowRight: "Right"
    };
    return namedCodes[code] || code;
}

function formatShortcutBinding(binding) {
    if (!binding || !binding.code) {
        return t("shortcutNotSet", "Not set");
    }
    const parts = [];
    if (binding.ctrlKey) {
        parts.push("Ctrl");
    }
    if (binding.altKey) {
        parts.push("Alt");
    }
    if (binding.shiftKey) {
        parts.push("Shift");
    }
    if (binding.metaKey) {
        parts.push("Meta");
    }
    parts.push(formatShortcutCode(binding.code));
    return parts.join("+");
}

function renderShortcutSettings() {
    getShortcutRows().forEach((row) => {
        const target = row.dataset.shortcutTarget;
        const captureButton = row.querySelector("[data-shortcut-capture]");
        const clearButton = row.querySelector("[data-shortcut-clear]");
        if (!target || !captureButton) {
            return;
        }
        const binding = state.shortcutBindings[target] || null;
        const capturing = state.shortcutCaptureTarget === target;
        captureButton.textContent = capturing
            ? t("shortcutWaiting", "Press a key")
            : formatShortcutBinding(binding);
        captureButton.classList.toggle("is-capturing", capturing);
        if (clearButton) {
            clearButton.disabled = !binding;
        }
    });
}

function setShortcutBinding(target, binding) {
    if (!target) {
        return;
    }
    if (binding && binding.code) {
        state.shortcutBindings[target] = binding;
    } else {
        delete state.shortcutBindings[target];
    }
    saveShortcutBindings();
    renderShortcutSettings();
}

function getShortcutFromEvent(event) {
    if (!event || !event.code || event.code === "ControlLeft" || SHORTCUT_MODIFIER_CODES.has(event.code)) {
        return null;
    }
    return {
        code: event.code,
        ctrlKey: Boolean(event.ctrlKey),
        altKey: Boolean(event.altKey),
        shiftKey: Boolean(event.shiftKey),
        metaKey: Boolean(event.metaKey)
    };
}

function matchesShortcut(binding, event) {
    if (!binding || !event) {
        return false;
    }
    return binding.code === event.code &&
        binding.ctrlKey === Boolean(event.ctrlKey) &&
        binding.altKey === Boolean(event.altKey) &&
        binding.shiftKey === Boolean(event.shiftKey) &&
        binding.metaKey === Boolean(event.metaKey);
}

function isShortcutTargetAvailable(target) {
    const element = ui[target];
    if (!element || element.hidden) {
        return false;
    }
    if ("disabled" in element && element.disabled) {
        return false;
    }
    if (!SHORTCUT_FOCUS_TARGETS.has(target) && typeof element.click !== "function") {
        return false;
    }
    const style = window.getComputedStyle(element);
    return style.display !== "none" && style.visibility !== "hidden" && element.getClientRects().length > 0;
}

function focusShortcutTarget(target) {
    const element = ui[target];
    if (target === "visionstage") {
        element.scrollIntoView({
            behavior: "smooth",
            block: "center"
        });
        return;
    }
    if (!element || typeof element.focus !== "function") {
        return;
    }

    // 今フォーカス中なら一度外す
    if (document.activeElement === element) {
        element.blur();
    } else if (document.activeElement &&
        typeof document.activeElement.blur === "function") {
        // 他の要素にフォーカス中でも外しておく
        document.activeElement.blur();
    }

    element.focus();

    if (target === "actionInput" &&
        typeof element.setSelectionRange === "function") {
        const end = element.value.length;
        element.setSelectionRange(end, end);
    } else {
        element.scrollIntoView({
            behavior: "smooth",
            block: "center"
        });

    }
}

function handleShortcutCapture(event) {
    if (!state.shortcutCaptureTarget) {
        return false;
    }
    if (event.code === "Escape") {
        state.shortcutCaptureTarget = "";
        renderShortcutSettings();
        return true;
    }
    if (event.code === "Backspace" || event.code === "Delete") {
        setShortcutBinding(state.shortcutCaptureTarget, null);
        state.shortcutCaptureTarget = "";
        renderShortcutSettings();
        return true;
    }
    const binding = getShortcutFromEvent(event);
    if (!binding) {
        return true;
    }
    setShortcutBinding(state.shortcutCaptureTarget, binding);
    state.shortcutCaptureTarget = "";
    renderShortcutSettings();
    return true;
}

function handleWindowShortcut(event) {
    if (handleShortcutCapture(event)) {
        return;
    }
    if (!state.shortcutPointerInsideWindow || event.code === "ControlLeft") {
        return;
    }
    for (const [target, binding] of Object.entries(state.shortcutBindings)) {
        if (!matchesShortcut(binding, event)) {
            continue;
        }
        event.preventDefault();
        if (!isShortcutTargetAvailable(target)) {
            return;
        }
        if (SHORTCUT_FOCUS_TARGETS.has(target)) {
            focusShortcutTarget(target);
            return;
        }
        if (target === "runButton") handleSearchRequest(event);
        else ui[target].click();
        return;
    }
}

function initShortcutSettings() {
    state.shortcutBindings = loadShortcutBindings();
    renderShortcutSettings();
    if (!ui.shortcutList) {
        return;
    }
    ui.shortcutList.addEventListener("click", (event) => {
        const captureButton = event.target.closest("[data-shortcut-capture]");
        if (captureButton) {
            const target = captureButton.dataset.shortcutTarget;
            state.shortcutCaptureTarget = state.shortcutCaptureTarget === target ? "" : target;
            renderShortcutSettings();
            return;
        }
        const clearButton = event.target.closest("[data-shortcut-clear]");
        if (!clearButton) {
            return;
        }
        setShortcutBinding(clearButton.dataset.shortcutTarget, null);
        if (state.shortcutCaptureTarget === clearButton.dataset.shortcutTarget) {
            state.shortcutCaptureTarget = "";
            renderShortcutSettings();
        }
    });
    window.addEventListener("keydown", handleWindowShortcut);
}

function initMemoLedger() {
    state.memoList = loadSeedMemos();
    renderSeedMemos(state.memoList);
    state.urlOverrides = parseUrlOverrides();
    state.urlOverridesAppliedNonEmu = false;
    state.urlOverridesAppliedEmu = false;
    applyUrlOverrides(false);
}

function setAutoTimerStatusText(message) {
    if (ui.autoTimerStatus) {
        ui.autoTimerStatus.textContent = message;
    }
}

function getAutoTimerStatusReadyText() {
    return t(
        "autoTimerStatusReady",
        "Preview is locked to performance.now() and ignores wall-clock changes."
    );
}

function getAutoTimerStatusIdleText() {
    return t(
        "autoTimerStatusIdle",
        "No timer anchor yet. Press Start Timer when the in-game timer begins."
    );
}

function computeAutoTimerSeconds(nowPerf = performance.now()) {
    if (!state.autoTimerAnchor) {
        return null;
    }
    const elapsedSeconds = Math.max(0, (nowPerf - state.autoTimerAnchor.perfNow) / 1000);
    return state.autoTimerAnchor.totalSeconds + elapsedSeconds;
}

function computeAutoTimerAppliedSeconds(nowPerf = performance.now()) {
    const seconds = computeAutoTimerSeconds(nowPerf);
    if (seconds === null) {
        return null;
    }
    return seconds - normalizeOffsetSeconds(state.offsetSeconds);
}

function updateAutoTimerButtons() {
    const hasAnchor = Boolean(state.autoTimerAnchor);
    if (ui.autoTimerUseButton) {
        ui.autoTimerUseButton.disabled = !hasAnchor || state.running;
    }
    if (ui.autoTimerResetButton) {
        ui.autoTimerResetButton.disabled = !hasAnchor || state.running;
    }
    if (ui.offsetSeconds) {
        ui.offsetSeconds.disabled = state.running || hasAnchor;
    }
    ui.autoTimerStartButton.disabled = state.running || hasAnchor;
}

function updateAutoTimerPreview() {
    const seconds = computeAutoTimerAppliedSeconds();
    if (ui.autoTimerPreview) {
        ui.autoTimerPreview.textContent = formatTimerPreview(seconds);
    }
    updateAutoTimerButtons();
}

function stopAutoTimerTicker() {
    if (state.autoTimerTickHandle !== null) {
        clearTimeout(state.autoTimerTickHandle);
        state.autoTimerTickHandle = null;
    }
}

function scheduleAutoTimerTick() {
    stopAutoTimerTicker();
    updateAutoTimerPreview();
    if (!state.autoTimerAnchor) {
        return;
    }
    const elapsedMs = Math.max(0, performance.now() - state.autoTimerAnchor.perfNow);
    const delay = 1000 - (Math.floor(elapsedMs) % 1000);
    state.autoTimerTickHandle = setTimeout(scheduleAutoTimerTick, Math.max(80, delay));
}

function setAutoTimerAnchorSeconds(totalSeconds, perfNow) {
    state.autoTimerAnchor = {
        totalSeconds,
        perfNow
    };
    setAutoTimerStatusText(getAutoTimerStatusReadyText());
    scheduleAutoTimerTick();
    window.dispatchEvent(new Event("battle-auto-timer-change"));
}

function setAutoTimerAnchor(parsed, perfNow) {
    setAutoTimerAnchorSeconds(parsedToTotalSeconds(parsed), perfNow);
}

function startManualAutoTimer(perfNow = performance.now()) {
    state.searchWindow = null;
    state.phaseBase = null;
    state.autoTimerBases.clear();
    state.normalTimerBases.clear();
    setAutoTimerAnchorSeconds(normalizeOffsetSeconds(state.offsetSeconds), perfNow);
}

// Keep the first boss and normal encounter separately for each clock source.
// Slime can supply elapsed time only for Burudoga.
function rememberAutoTimerSeed(sample, seed, branch) {
    if (!sample || sample !== state.autoTimerLastUse || !Number.isFinite(sample.perfNow)) return;
    const {fromAudio, perfNow} = sample;
    const capture = sample.audioSample ?? sample;
    const bases = DISTINCT_PHASES.get(branch) === NORMAL_BATTLE_PHASE ? state.normalTimerBases : state.autoTimerBases;
    const base = bases.get(fromAudio);
    if (!base || base.capture === capture || (base.branch === SLIME_BRANCH && branch !== SLIME_BRANCH)) {
        // Rechecks of this Burudoga capture still need the original prediction.
        const slimeReference = branch === BURUDOGA_BRANCH
            ? (base?.branch === SLIME_BRANCH ? base : base?.slimeReference) : null;
        bases.set(fromAudio, {capture, perfNow, seed, branch, slimeReference});
    }
}

// A recheck must not use the seed inferred from the same observations.
function bossReferenceSeed(timeUnits) {
    const base = state.phaseBase;
    if (!base || DISTINCT_PHASES.has(base.branch)) return null;
    if (timeUnits > base.timeUnits) return base.seed;
    return timeUnits === base.timeUnits ? base.referenceSeed : null;
}

window.battleAutoTimer = Object.freeze({
    isRunning: () => state.autoTimerAnchor !== null,
    // [start, end) BigInt windows, or [] to use the normal search.
    querySeedRanges(input = ui.actionInput.value) {
        const sample = state.autoTimerLastUse;
        if (!ui.phaseMode.checked || !ui.advancedPhase.checked || !state.autoTimerAnchor || !sample
            || extractInputTimeText(input) !== sample.timeText
            || (getAutoTimerFractionDigits() ?? 0) !== sample.fractionDigits) return [];
        const branch = state.active?.branch;
        if (branch === SLIME_BRANCH) return [];
        const targetPhase = DISTINCT_PHASES.get(branch);
        const capture = sample.audioSample ?? sample;
        let base = state.autoTimerBases.get(sample.fromAudio);
        if (base?.capture === capture) base = base.slimeReference;
        if (base?.branch === SLIME_BRANCH && branch !== BURUDOGA_BRANCH) base = null;
        // Prefer the same dispatcher. On its first capture (including rechecks),
        // borrow elapsed time from the other dispatcher, never its phase.
        const normal = state.normalTimerBases.get(sample.fromAudio);
        if (normal && normal.capture !== capture && normal.perfNow < sample.perfNow && (targetPhase || !base)) {
            base = normal;
        }
        if (!base || !Number.isFinite(sample.perfNow) || sample.perfNow <= base.perfNow) return [];
        // Both endpoints use the monotonic seed timestamp (BGM onset + that
        // encounter's signed lag), independent of message delivery and re-anchoring.
        const deltaUs = BigInt(Math.round((sample.perfNow - base.perfNow) * 1000));
        const clocksPerFrame = FRAME_TICKS_32 * DS_TIMER_PRESCALER / 32n; // 560190
        if (targetPhase || DISTINCT_PHASES.has(base.branch)) {
            // Normal encounters use their measured band even on consecutive fights.
            // Project the absolute time onto the target phase before rounding.
            // A prior boss can supply the phase even if only the normal encounter
            // has a timestamp from this clock source.
            const bossSeed = !targetPhase && base.branch !== SLIME_BRANCH
                ? bossReferenceSeed(sample.inputTimeUnitsAtUse) : null;
            const phase = targetPhase ?? (bossSeed === null ? INITIAL_PHASE
                : {center32: seedPhase32(bossSeed), radius: ADVANCED_RADIUS});
            const {center32, radius} = phase;
            const originClocks = (base.seed * 32n - center32) * DS_TIMER_PRESCALER / 32n;
            const frame = dividePositiveBigIntRounded(originClocks * MICROSECONDS_PER_SECOND + deltaUs * DS_TIMER_CLOCK_HZ,
                MICROSECONDS_PER_SECOND * clocksPerFrame);
            const first = frame - PREDICTED_FRAME_RADIUS;
            const last = frame + PREDICTED_FRAME_RADIUS;
            if (first < 1n) return [];
            return phaseSeedWindows({
                start: (first * FRAME_TICKS_32 + center32) / 32n - radius,
                end: (last * FRAME_TICKS_32 + center32) / 32n + radius + 1n
            }, phase);
        }
        const frame = dividePositiveBigIntRounded(deltaUs * DS_TIMER_CLOCK_HZ,
            MICROSECONDS_PER_SECOND * clocksPerFrame);
        if (frame <= 1n) return [];
        return [frame - 1n, frame, frame + 1n].map(k => {
            const center = base.seed + dividePositiveBigIntRounded(k * FRAME_TICKS_32, 32n);
            return [center - ADVANCED_RADIUS, center + ADVANCED_RADIUS + 1n];
        });
    },
    startFromCapture(captureTime) {
        if (state.autoTimerAnchor || !Number.isFinite(captureTime)
            || captureTime < 0 || captureTime > performance.now()) {
            return false;
        }
        setOffsetSeconds(0);
        startManualAutoTimer(captureTime);
        return true;
    },
    sampleAudioFrame(onset) {
        const now = performance.now();
        if (!state.autoTimerAnchor || !Number.isFinite(onset) || onset < state.autoTimerAnchor.perfNow
            || onset > now || now - onset > 3000 || state.autoTimerLastUse?.perfNow >= onset) return null;
        // OCR may identify the enemy several seconds later. Freeze both clocks now.
        return {onset, seconds: computeAutoTimerAppliedSeconds(onset),
            autoTimerInternalSec: computeAutoTimerSeconds(now)};
    },
    applyAudioFrame(sample, lagMs) {
        const captureTime = sample.onset + lagMs;
        if (!state.autoTimerAnchor || state.running || composing || !Number.isFinite(captureTime)
            || captureTime < state.autoTimerAnchor.perfNow) return null;
        const last = state.autoTimerLastUse;
        if (last?.audioSample === sample) {
            // OCR can move this provisional boss capture backwards, never a manual edit.
            if (extractInputTimeText(ui.actionInput.value) !== last.timeText
                || (getAutoTimerFractionDigits() ?? 0) !== last.fractionDigits) return null;
        } else if (last?.perfNow >= Math.min(sample.onset, captureTime)) return null;
        applyAutoTimerToInput(captureTime, sample.seconds + lagMs / 1000);
        state.autoTimerLastUse.audioSample = sample;
        // OCR may resolve the first capture after its provisional seed was found.
        const base = state.autoTimerBases.get(true);
        if (base?.capture === sample) base.perfNow = captureTime;
        state.autoTimerLastUse.autoTimerInternalSec = sample.autoTimerInternalSec;
        return {time: state.autoTimerLastUse.timeText,
            fraction: formatFractionDigits(state.autoTimerLastUse.fractionDigits)};
    }
});

function clearAutoTimerAnchor() {
    state.searchWindow = null;
    state.autoTimerAnchor = null;
    state.phaseBase = null;
    state.autoTimerBases.clear();
    state.normalTimerBases.clear();
    state.autoTimerAppliedPrefix = "";
    state.autoTimerLastUse = null;
    state.autoTimerCorrectionCount = 0;
    clearAutoTimerFractionHideTimer();
    setAutoTimerFractionDigits(null, "");
    stopAutoTimerTicker();
    updateAutoTimerPreview();
    setAutoTimerStatusText(getAutoTimerStatusIdleText());
    window.dispatchEvent(new Event("battle-auto-timer-change"));
}

function extractActionSuffix(text) {
    const tokens = text.trim().split(/\s+/).filter(Boolean);
    if (tokens[0] === "b") {
        tokens.shift();
    }
    if (tokens.length <= 3) {
        return "";
    }
    return tokens.slice(3).join(" ");
}

function focusActionInputAtTop() {
    requestAnimationFrame(() => {
        if (!ui.actionInput) {
            return;
        }
        ui.actionInput.focus({preventScroll: true});
        const end = ui.actionInput.value.length;
        ui.actionInput.setSelectionRange(end, end);
    });
}

function getPreciseSearchTimeUnits(parsed, rawInput) {
    const baseUnits = BigInt(parsedToTotalSeconds(parsed) * AUTO_TIMER_FRACTION_SCALE);
    const fractionDigits = getAutoTimerFractionDigits();
    if (
        fractionDigits === null ||
        fractionDigits === 0 ||
        extractInputTimeText(rawInput) !== state.autoTimerFractionSourceTimeText
    ) {
        return baseUnits;
    }
    return baseUnits + BigInt(fractionDigits);
}

function computeSeedRange(totalTimeUnits, offsetSeconds, rangeSeconds, threads) {
    const offset = offsetSecondsToTimeUnits(offsetSeconds);
    const range = BigInt(Math.round(rangeSeconds * AUTO_TIMER_FRACTION_SCALE));
    const unitScale = BigInt(AUTO_TIMER_FRACTION_SCALE);
    const numerator1 = 2n * (totalTimeUnits - offset) - range;
    const numerator2 = 2n * (totalTimeUnits - offset) + range;
    const start = (numerator1 * DS_TIMER_CLOCK_HZ) / (2n * DS_TIMER_PRESCALER * unitScale);
    const end   = (numerator2 * DS_TIMER_CLOCK_HZ) / (2n * DS_TIMER_PRESCALER * unitScale);
    return splitRange(start < 1n ? 1n : start, end, threads);
}

function splitRange(start, end, threads) {
    const ranges = [];
    if (end <= start) {
        return ranges;
    }
    const length = end - start;
    const chunk = (length + BigInt(threads) - 1n) / BigInt(threads);
    for (let i = 0; i < threads; i += 1) {
        const rangeStart = start + chunk * BigInt(i);
        const rangeEnd = rangeStart + chunk > end ? end : rangeStart + chunk;
        if (rangeStart < rangeEnd) {
            ranges.push({start: rangeStart, end: rangeEnd});
        }
    }
    return ranges;
}

// Scan every frame in the configured range. Keeping the signed phase in
// 1/32 ticks is exactly equivalent to seed + k * 280095/32, without rounding.
function phaseSeedWindows({start, end}, {center32, radius}) {
    const windows = [];
    const first = start * 32n / FRAME_TICKS_32;
    const last = end * 32n / FRAME_TICKS_32 + 1n;
    for (let frame = first; frame <= last; frame++) {
        const base = frame * FRAME_TICKS_32 + center32;
        const lo = ((base + 31n) >> 5n) - radius;
        const hi = (base >> 5n) + radius + 1n;
        const from = lo < start ? start : lo;
        const to = hi > end ? end : hi;
        if (from < to) windows.push([from, to]);
    }
    return windows;
}

function enqueuePreload(task) {
    state.preloadQueue = state.preloadQueue.then(task).catch((err) => {
        console.error("preload queue task failed:", err);
    });
    return state.preloadQueue;
}

async function ensureWorkerScript(signal) {
    if (state.workerScriptText) {
        return;
    }
    try {
        const response = await fetch("worker.js", {signal});
        state.workerScriptText = await response.text();
        const blob = new Blob([state.workerScriptText], {type: "application/javascript"});
        state.workerBlobUrl = URL.createObjectURL(blob);
    } catch (err) {
        if (signal?.aborted) throw err;
        console.error("worker.js preload failed:", err);
        appendLog("worker.js preload failed");
    }
}

async function ensureModulePayload(moduleUrl, signal) {
    if (state.moduleCache.has(moduleUrl)) {
        return state.moduleCache.get(moduleUrl);
    }

    const jsText = await fetch(moduleUrl, {signal}).then((r) => r.text());

    const payload = {jsText};
    state.moduleCache.set(moduleUrl, payload);
    return payload;
}


function preloadModule(moduleUrl) {
    return enqueuePreload(async () => {
        if (!state.preload) {
            return;
        }
        try {
            await ensureWorkerScript();
            await ensureModulePayload(moduleUrl);
            appendLog(`preloaded ${moduleUrl}`);
        } catch (err) {
            console.error("module preload failed:", err);
            appendLog("preload failed");
        }
    });
}

function createWorkerClient(workerUrl) {
    const worker = new Worker(workerUrl || "worker.js");
    let counter = 0;
    const pending = new Map();

    worker.onmessage = (event) => {
        const {id, type, ...payload} = event.data;
        const entry = pending.get(id);
        if (!entry) return;
        pending.delete(id);
        entry.resolve({type, ...payload});
    };

    function call(type, payload) {
        return new Promise((resolve, reject) => {
            const id = ++counter;
            pending.set(id, {resolve, reject});
            worker.postMessage({id, type, ...payload});
        });
    }

    return {
        worker,
        call,

        // ここは将来拡張用に残すだけでOK
        ready: () => Promise.resolve(),

        terminate() {
            worker.terminate();
            // A terminated worker never replies. Unblock runSearch's finally block.
            for (const entry of pending.values()) entry.reject(new DOMException("Worker stopped", "AbortError"));
            pending.clear();
        }
    };
}


async function loadManifest() {
    try {
        const response = await fetch("emulators.json", {cache: "no-store"});
        if (!response.ok) {
            throw new Error("manifest not found");
        }
        const data = await response.json();
        if (!Array.isArray(data) || !data.length) {
            throw new Error("manifest empty");
        }
        state.emulators = data;
        populateEmulators();
        setActiveEmulator(0);
        applyUrlOverrides(true);
        state.emulatorStatusKey = "ready";
        ui.emulatorStatus.textContent = t("ready", "ready");
    } catch (err) {
        console.error("manifest load failed:", err);
        state.emulatorStatusKey = "missing";
        ui.emulatorStatus.textContent = t("missing", "missing");
        ui.emulatorSelect.innerHTML = "";
        ui.emulatorMeta.textContent = "emulators.json not available";
        ui.runButton.disabled = true;
        appendLog("manifest load failed");
    }
}

function populateEmulators() {
    const previous = ui.emulatorSelect.value;
    ui.emulatorSelect.innerHTML = "";
    const autoBranches = new Set();
    state.emulators.forEach((emu, index) => {
        // A distinct option lets the user pin even the first build after OCR selected it.
        if (MULTI_VARIANT_BRANCHES.has(emu.branch) && !autoBranches.has(emu.branch)) {
            autoBranches.add(emu.branch);
            const label = emu.branch === "gaikotu_new_arugo"
                ? (state.lang === "ja" ? "がいこつ 1vs1 ALL" : "Skeleton 1vs1 ALL")
                : t("autoVariants", "Auto (all variants)");
            ui.emulatorSelect.appendChild(new Option(`${label} [${emu.branch}]`, `auto:${emu.branch}`));
        }
        ui.emulatorSelect.appendChild(new Option(`${emu.label} [${emu.branch}]`, String(index)));
    });
    if (previous) ui.emulatorSelect.value = previous;
}

function setActiveEmulator(index, {manual = false} = {}) {
    const selected = state.emulators[index];
    if (!selected) return;
    const {branch} = selected;
    const allVariants = !manual && MULTI_VARIANT_BRANCHES.has(branch);
    const emulator = manual ? selected :
        state.emulators.find(e => e.branch === branch && e.id?.endsWith("_gouketu")) || selected;
    ui.emulatorSelect.value = allVariants ? `auto:${branch}` : String(state.emulators.indexOf(emulator));
    if (state.active === emulator && state.searchAllVariants === allVariants) return;

    const sameBoss = state.active?.branch === branch;
    if (!sameBoss) state.searchWindow = null;
    else if (state.searchWindow) state.searchWindow.table = null;
    const command = sameBoss && state.visionSearch?.command;
    state.active = emulator;
    state.searchAllVariants = allVariants;
    state.visionSearch = null;
    state.pendingSearch = null;
    if (state.running) {
        state.searchController.abort();
        clearOutputs();
    }
    window.dispatchEvent(new Event("vision-emulator-change"));
    ui.emulatorMeta.textContent = allVariants ? branch : `${branch} :: ${emulator.module}`;
    appendLog(`selected emulator ${allVariants ? `auto:${branch}` : emulator.label}`);
    if (state.preload) {
        const moduleUrl = new URL(emulator.module, window.location.href).toString();
        preloadModule(moduleUrl);
    }
    if (command) window.requestVisionSearch(command, emulator);
}

function parseInput(text) {
    const tokens = text.trim().split(/\s+/).filter(Boolean);
    const isConsoleCommand = tokens[0] === "b";
    if (isConsoleCommand) {
        tokens.shift();
    }
    if (tokens.length < 4) {
        return {error: "input needs time and actions"};
    }
    const hours = Number.parseInt(tokens[0], 10);
    const minutes = Number.parseInt(tokens[1], 10);
    const seconds = Number.parseInt(tokens[2], 10);
    if (![hours, minutes, seconds].every(Number.isFinite)) {
        return {error: "invalid time format"};
    }
    return {
        hours,
        minutes,
        seconds,
        actions: isConsoleCommand ? ["b", ...tokens.slice(3)] : tokens.slice(3)
    };
}

function timerSampleForInput(rawInput, preciseTimeUnits) {
    const lastUse = state.autoTimerLastUse;
    // Adding actions after capture is fine; editing the sampled time is not.
    if (!lastUse || extractInputTimeText(rawInput) !== lastUse.timeText
        || preciseTimeUnits !== lastUse.inputTimeUnitsAtUse) return null;
    return lastUse;
}

function applySearchResultAutoTimerCorrection(seed) {
    const lastUse = state.autoTimerLastUse;
    if (!lastUse) {
        return false;
    }

    const seedTimeUnits = computeSeedTimeUnits(seed);
    const periodUnits = offsetSecondsToTimeUnits(lastUse.offsetSecondsAtUse);
    if (lastUse.fromAudio) {
        const seedSeconds = Number(seed) * Number(DS_TIMER_PRESCALER) / Number(DS_TIMER_CLOCK_HZ);
        // Search subtracts Offset from the input; the preview also subtracts
        // Offset from the internal clock. Keep manual and BGM captures aligned.
        const inputSeconds = seedSeconds + lastUse.offsetSecondsAtUse;
        setAutoTimerAnchorSeconds(inputSeconds + lastUse.offsetSecondsAtUse, lastUse.perfNow);
        state.autoTimerCorrectionCount += 1;
        return true; // Keep the captured fraction intact for the memo.
    }
    const correctedTimeUnits = periodUnits > 0n
        ? seedTimeUnits
            + divideBigIntByPositiveRounded(lastUse.preciseTimeUnitsAtUse - seedTimeUnits, periodUnits) * periodUnits
        : seedTimeUnits;
    const correctedSeconds = scaledTimeUnitsToSeconds(correctedTimeUnits);

    setAutoTimerAnchorSeconds(correctedSeconds, lastUse.perfNow);
    state.autoTimerCorrectionCount += 1;

    const preciseTime = splitScaledTimeUnits(correctedTimeUnits);
    setAutoTimerFractionDigits(
        preciseTime.fraction,
        formatActionTime(preciseTime.wholeSeconds)
    );

    return true;
}

function applyLanguage(lang) {
    const config = window.APP_CONFIG || {};
    const dictionary = config.i18n ? config.i18n[lang] : null;
    if (!dictionary) {
        return;
    }
    document.querySelectorAll("[data-i18n]").forEach((node) => {
        const key = node.getAttribute("data-i18n");
        if (dictionary[key]) {
            node.textContent = dictionary[key];
        }
    });
    if (state.emulatorStatusKey) {
        ui.emulatorStatus.textContent = dictionary[state.emulatorStatusKey] || state.emulatorStatusKey;
    }
    document.documentElement.dataset.lang = lang;
    document.documentElement.lang = lang;
    state.lang = lang;
    if (state.emulators.length) populateEmulators();
    setSeedState(state.seedStatus.text, state.seedStatus.count);
    localStorage.setItem("dq9Lang", lang);
    renderSeedMemos(state.memoList);
    setAutoTimerStatusText(
        state.autoTimerAnchor ? getAutoTimerStatusReadyText() : getAutoTimerStatusIdleText()
    );
    updateAutoTimerPreview();
    renderShortcutSettings();
}

function applyTheme(theme) {
    document.documentElement.dataset.theme = theme;
    state.theme = theme;
    localStorage.setItem("dq9Theme", theme);
}

function updatePhaseOptions() {
    ui.phaseMode.disabled = state.running;
    ui.phaseFallback.disabled = ui.phaseMode.disabled || !ui.phaseMode.checked;
    ui.advancedPhase.disabled = ui.phaseFallback.disabled;
}

function initSettings() {
    const config = window.APP_CONFIG || {};
    const themes = config.themes || [];
    ui.themeSelect.innerHTML = "";
    themes.forEach((themeName) => {
        const option = document.createElement("option");
        option.value = themeName;
        option.textContent = themeName;
        ui.themeSelect.appendChild(option);
    });
    ui.themeSelect.value = state.theme;
    ui.langSelect.value = state.lang;
    ui.preloadToggle.checked = state.preload;
    ui.phaseMode.checked = localStorage.getItem(PHASE_MODE_STORAGE_KEY) !== "full";
    ui.phaseFallback.checked = localStorage.getItem(PHASE_FALLBACK_STORAGE_KEY) === "1";
    ui.advancedPhase.checked = localStorage.getItem(ADVANCED_PHASE_STORAGE_KEY) !== "0";
    updatePhaseOptions();
    state.shortcutBindings = loadShortcutBindings();
    applyLanguage(state.lang);
    applyTheme(state.theme);
    setOffsetSeconds(DEFAULT_OFFSET_SECONDS);
    setSearchRangeSeconds(DEFAULT_SEARCH_RANGE_SECONDS);
    clearAutoTimerAnchor();
    renderShortcutSettings();
}

function formatSpeed(speed) {
    return `${speed.toFixed(3)} (M turns/s)`;
}

function logWorkerSpeed(label, result) {
    const {turns} = result;
    const elapsedMs = result.elapsedMs || 1;
    const speed = Number(turns) / elapsedMs / 1000;
    appendLog(`${label} turns=${turns} elapsed=${elapsedMs}ms speed=${formatSpeed(speed)}`);
    return speed;
}

async function scanSeedRanges(clients, ranges, moduleKey, phase, prediction = null) {
    const status = phase ? "phaseRunning" : "running";
    setSeedState(status, 0);
    let totalFound = 0;
    let foundSeed = "";
    let foundIndex = -1;
    let matches = [];
    let bestSpeed = 0;
    let candidates = 0n;
    await Promise.all(clients.map(async (client, index) => {
        const range = ranges[index];
        const seedWindows = prediction ?? (phase ? phaseSeedWindows(range, phase) : undefined);
        if (seedWindows) {
            for (const [from, to] of seedWindows) candidates += to - from;
        }
        // prepare has already loaded the module in this worker.
        const result = await client.call("bruteforce", {
            moduleKey, resultIndex: 0, seedWindows,
            startSeed: range.start.toString(), endSeed: range.end.toString()
        });
        if (result.type !== "bruteforce-done" || typeof result.found !== "number") {
            throw new Error(result.message || "seed search failed");
        }
        totalFound += result.found;
        setSeedState(status, totalFound);
        if (result.seed) {
            foundSeed = result.seed;
            foundIndex = index;
            matches = result.matches ?? [];
        }
        const speed = logWorkerSpeed(`worker ${index + 1}`, result);
        if (speed > bestSpeed) bestSpeed = speed;
    }));
    if (phase) appendLog(`${prediction ? "advanced" : "phase"}: ${candidates} seeds checked, ${totalFound} matched`);
    return {totalFound, foundSeed, foundIndex, bestSpeed, matches};
}

window.resetVisionSearch = ({clearActions = false} = {}) => {
    state.searchWindow = null;
    state.visionSearch = null;
    if (!clearActions) return;
    // Keep the sample (including its fraction) independent of OCR actions.
    const time = extractInputTimeText(ui.actionInput.value);
    ui.actionInput.value = /^\d+ \d+ \d+$/.test(time) ? `${time} ` : "";
    restoreAutoTimerFractionForInput(ui.actionInput.value);
};

window.requestVisionSearch = (command, target) => {
    if (!state.active || !target || command !== ui.actionInput.value || parseInput(command).error) return;
    const selector = typeof target === "string" ? target : target.id || target.branch;
    if (target !== state.active && selector !== state.active.branch &&
        state.emulators[findEmulatorIndexBySelector(selector)] !== state.active) return;
    const time = extractInputTimeText(command);
    if (!state.visionSearch || state.visionSearch.time !== time) {
        state.visionSearch = {time, command: ""};
    }
    const battle = state.visionSearch;
    if (battle.finalVisionInput !== undefined || battle.command === command) return;
    battle.command = command;
    updateVisionMemo(battle);
    // The disabled button ignores clicks. Keep only the newest recognition.
    if (state.running) state.pendingSearch = {rawInput: command, battle};
    else ui.runButton.click();
};

function displayedTable(branch, seed, output) {
    const hasRows = /^turn\b[^\n]*\baAct\b/m.test(output);
    if (branch !== "gerunikku1_new_arugo" && branch !== "barabosu_new_arugo" && branch !== "kira_ama_new_arugo" &&
        branch !== "gaikotu_new_arugo" && branch !== "gaikotu_pair_new_arugo") {
        return hasRows ? {seed, complete: true} : null;
    }
    // In ALL mode the worker joins matching builds under separate headings.
    // A complete build must not suppress rechecks for another build's common move.
    const sections = output.trimStart().split(/(?=^=== .+ ===$)/m);
    const complete = sections.every(section => /^SEARCH_STATUS complete$/m.test(section));
    // A common move and branches can appear even without any future rows.
    return complete || hasRows || /^T\d+ 共通手:/m.test(output) ? {seed, complete} : null;
}

async function runSearch({rawInput = ui.actionInput.value, seedOnly = false, manual = false} = {}) {
    if (!state.active) {
        return;
    }
    if (state.running) {
        // Keep only the latest request, without including the next half-typed action.
        state.pendingSearch = {rawInput, seedOnly, manual};
        return;
    }

    const threads = Math.max(1, Math.min(32, parseIntValue(ui.threads) || 4));
    const input = rawInput.trim();
    if (!input) {
        appendLog("input is empty");
        return;
    }

    const parsed = parseInput(input);
    if (parsed.error) {
        appendLog(parsed.error);
        return;
    }
    restoreAutoTimerFractionForInput(input);
    const preciseTimeUnits = getPreciseSearchTimeUnits(parsed, input);
    const runStartedAtPerf = performance.now();
    const timerSample = timerSampleForInput(input, preciseTimeUnits);
    const shouldCorrectAutoTimer = timerSample
        && runStartedAtPerf - timerSample.perfNow <= AUTO_TIMER_CORRECTION_LIMIT_MS
        && (timerSample.fromAudio || input.trim() === timerSample.inputText.trim());

    const {offsetSeconds, searchRangeSeconds} = state;
    const battle = state.visionSearch?.command === rawInput ? state.visionSearch : null;
    const branch = state.active.branch;
    const base = state.phaseBase;
    const distinctPhase = DISTINCT_PHASES.get(branch);
    // A manual timer correction can change the displayed fraction between
    // observations. Track that capture for phase estimates only.
    const slimeRecheck = branch === SLIME_BRANCH && base?.branch === SLIME_BRANCH
        && (base.timeUnits === preciseTimeUnits || (base.sample && base.sample === state.autoTimerLastUse
            && base.sample.timeText === extractInputTimeText(input)));
    const phaseSample = timerSample ?? (slimeRecheck ? base.sample : null);
    const referenceSeed = distinctPhase ? null : bossReferenceSeed(preciseTimeUnits);
    let phase = null;
    if (ui.phaseMode.checked) {
        phase = distinctPhase ?? (referenceSeed === null ? INITIAL_PHASE : {center32: seedPhase32(referenceSeed), radius: 24n});
    }
    const prediction = timerSample ? window.battleAutoTimer.querySeedRanges(input) : [];
    const fallback = ui.phaseFallback.checked;
    // Manual and OCR actions share one window for the same boss and capture.
    if (state.searchWindow?.timeUnits !== preciseTimeUnits) {
        state.searchWindow = {timeUnits: preciseTimeUnits, table: null};
    }
    const searchWindow = state.searchWindow;
    if (searchWindow.range !== searchRangeSeconds) {
        searchWindow.range = searchRangeSeconds;
        searchWindow.expanded = false;
    }
    const expanded = phase && !fallback && searchWindow.expanded;
    const rangeSeconds = expanded ? searchRangeSeconds + 1 : searchRangeSeconds;
    const ranges = computeSeedRange(preciseTimeUnits, offsetSeconds, rangeSeconds, threads);
    if (!ranges.length) {
        appendLog("invalid time range");
        return;
    }

    // Keep the current tactics visible during both manual and OCR rechecks.
    const {table} = searchWindow;
    if (!table) clearOutputs();
    state.searchController = new AbortController();
    const {signal} = state.searchController;
    ui.runButton.disabled = true;
    updatePhaseOptions();
    updateAutoTimerButtons();
    setSeedState(phase ? "phaseRunning" : "running", 0);
    const inputActions = parsed.actions.join(" ");

    const clients = [];
    signal.addEventListener("abort", () => clients.forEach(client => client.terminate()));
    try {
        // A Lv7 opening HUD can exceed Lv6's maxima. Do not let an impossible
        // Lv6 build fail preparation for the whole skeleton ALL search.
        const lv7Only = state.searchAllVariants && branch === "gaikotu_new_arugo" &&
            parsed.actions.some(token => (token.startsWith("hp=") && Number(token.slice(3)) > 46) ||
                                         (token.startsWith("mp=") && Number(token.slice(3)) > 15));
        const builds = state.searchAllVariants ? [state.active, ...state.emulators] : [state.active];
        const urls = [];
        for (const emulator of builds) {
            if (emulator.branch !== branch || (lv7Only && emulator.id !== "gaikotu_lv7")) continue;
            const url = new URL(emulator.module, window.location.href).href;
            if (!urls.includes(url)) urls.push(url);
        }
        if (!urls.length) throw new Error("gaikotu_lv7 is unavailable");
        const moduleUrl = urls[0];
        const payloads = await Promise.all(urls.map(url => ensureModulePayload(url, signal)));
        const payload = payloads[0];
        await ensureWorkerScript(signal);
        signal.throwIfAborted();
        // Compare all predicted frames together, including ties across builds.
        // Only initialize the remaining WASM instances on a normal scan.
        let combinationCount;
        async function prepareWorkers(target) {
            const first = clients.length;
            while (clients.length < target) clients.push(createWorkerClient("worker.js"));
            const results = await Promise.all(clients.slice(first).flatMap(client =>
                urls.map((moduleKey, i) => client.call("prepare", {
                    moduleKey, moduleSource: payloads[i].jsText, input: inputActions
                }))
            ));
            combinationCount ??= results[0].count;
            const failed = results.find(result => !result.count || result.count !== combinationCount);
            if (failed) {
                appendLog(failed.message || failed.error || "input parse failed");
                setSeedState("error");
                return false;
            }
            if (!first && combinationCount > 1) {
                appendLog(`multiple combinations detected (${combinationCount}), using first`);
            }
            return true;
        }
        if (!await prepareWorkers(prediction.length ? 1 : ranges.length)) return;

        const scanStart = performance.now();
        let scan;
        if (prediction.length) {
            appendLog(`advanced: ${prediction.map(([start, end]) => `[${start}, ${end})`).join(" ")}`);
            scan = await scanSeedRanges(clients, ranges, moduleUrl, phase, prediction);
            if (signal.aborted || (battle && battle !== state.visionSearch)) return;
            if (!scan.totalFound) appendLog("advanced miss: retrying normal phase search");
        }
        const advanced = Boolean(scan?.totalFound);
        if (!advanced) {
            if (clients.length < ranges.length && !await prepareWorkers(ranges.length)) return;
            appendLog(`range ${ranges[0].start} -> ${ranges.at(-1).end} using ${ranges.length} workers`);
            if (phase) {
                const source = referenceSeed === null ? "" : ` from seed ${referenceSeed}`;
                appendLog(`phase: ${Number(phase.center32) / 32} ±${phase.radius} ticks${source}`);
            }
            scan = await scanSeedRanges(clients, ranges, moduleUrl, phase);
        }
        if (scan.totalFound === 0) {
            if (signal.aborted || (battle && battle !== state.visionSearch)) return;
            if (phase && fallback) {
                appendLog("phase miss: retrying full range");
                phase = null;
                scan = await scanSeedRanges(clients, ranges, moduleUrl, null);
            } else if (phase && !expanded) {
                searchWindow.expanded = true;
                const wider = computeSeedRange(preciseTimeUnits, offsetSeconds, searchRangeSeconds + 1, clients.length);
                scan = await scanSeedRanges(clients, wider, moduleUrl, phase);
            }
        }
        if (signal.aborted || (battle && battle !== state.visionSearch)) return;
        const {totalFound, foundSeed, foundIndex, bestSpeed} = scan;
        if (totalFound > 1 && table) {
            // Shortening the input can make a previously unique seed ambiguous.
            searchWindow.table = null;
            clearOutputs();
        }
        ui.seedElapsed.textContent = `${Math.max(1, Math.round(performance.now() - scanStart))} ms`;
        if (bestSpeed) ui.seedSpeed.textContent = formatSpeed(bestSpeed);
        if (!foundSeed || totalFound !== 1) {
            if (slimeRecheck) {
                state.phaseBase = null;
                const origin = phaseSample && state.autoTimerBases.get(phaseSample.fromAudio);
                if (origin?.branch === SLIME_BRANCH && origin.capture === (phaseSample.audioSample ?? phaseSample)) {
                    state.autoTimerBases.delete(phaseSample.fromAudio);
                }
            }
            setSeedState("notFound", totalFound);
            if (totalFound > 1) {
                appendLog("multiple seeds found");
            }
            else appendLog("seed not found");
            return;
        }

        const matchType = advanced ? "advanced"
            : !phase ? "full" : distinctPhase ? "distinct" : referenceSeed === null ? "fixed" : "relative";
        setSeedState(phase ? `memoMatch_${matchType}` : "found", totalFound);
        const sameTable = table?.seed === foundSeed;
        const sameCompleteTable = sameTable && table.complete;
        if (!manual && battle && sameCompleteTable) return;
        const seed = BigInt(foundSeed);
        // 通常戦闘の結果でボス戦・初戦スライムの推定基準を上書きしない。
        if (distinctPhase !== NORMAL_BATTLE_PHASE) {
            state.phaseBase = {seed, timeUnits: preciseTimeUnits, referenceSeed, branch};
            if (branch === SLIME_BRANCH) state.phaseBase.sample = phaseSample;
        }
        rememberAutoTimerSeed(phaseSample, seed, branch);
        for (const {foundTurn, inputTurns} of scan.matches) {
            appendLog(`foundTurn=${foundTurn} inputTurns=${inputTurns}`);
        }
        const waitingForAction = branch !== HAGURE_BRANCH && scan.matches.length > 0
            && scan.matches.every(m => m.foundTurn > m.inputTurns);
        // A partial table stays visible but still needs the next observation.
        seedOnly = waitingForAction || (seedOnly && (!advanced || sameCompleteTable));
        if (seedOnly && !sameTable) {
            // Never label an old table with a newly identified seed.
            searchWindow.table = null;
            ui.dumpOutput.value = waitingForAction
                ? (state.lang === "ja" ? "味方の行動確定待ち" : "Waiting for the hero's action") : "";
        }
        // Keep the seed label paired with the displayed table until its replacement is ready.
        const replacingTable = Boolean(table) && !seedOnly;
        if (!replacingTable) setSeedValues(foundSeed, parsed, preciseTimeUnits);
        appendLog(`${phase ? "estimated" : "found"} seed ${foundSeed}, phase ${Number(seedPhase32(seed)) / 32}`);
        // Persist before requesting tactics: that worker can fail or be interrupted.
        recordSeedMemo(seed, matchType, parsed, input, preciseTimeUnits, timerSample?.autoTimerInternalSec, battle);
        if (seedOnly) return;

        // These branches identify seeds without searching for tactics.
        if (branch === SLIME_BRANCH || branch === HAGURE_BRANCH) {
            const slime = branch === SLIME_BRANCH;
            ui.dumpOutput.value = state.lang === "ja"
                ? `${slime ? "スライム" : "はぐれメタル"}戦はシード照合のみです。`
                : `${slime ? "Slime" : "Liquid Metal Slime"} supports seed matching only.`;
            if (shouldCorrectAutoTimer) applySearchResultAutoTimerCorrection(seed);
            return;
        }

        clients.forEach((client, index) => {
            if (index !== foundIndex) {
                client.terminate();
            }
        });

        const searchClient = clients[foundIndex];
        let searchResult = await searchClient.call("search", {
            moduleUrl,
            resultIndex: 0,
            seed: foundSeed,
            numThreads: threads,
            dropbug: true,
            moduleKey: moduleUrl,
            moduleSource: payload.jsText,
        });

        if (searchResult.type === "error") {
            console.info(searchResult.message);
            throw new Error(searchResult.message);
        }

        if (searchResult.output.startsWith("SearchRequest failed")) {
            searchResult = await searchClient.call("search", {
                moduleUrl,
                resultIndex: 0,
                seed: foundSeed,
                numThreads: threads,
                dropbug: false,
                moduleKey: moduleUrl,
                moduleSource: payload.jsText,
            });
        }

        if (battle && battle !== state.visionSearch) return;
        if (!searchResult.output?.trim()) throw new Error(searchResult.message || "empty tactics result");
        if (replacingTable) setSeedValues(foundSeed, parsed, preciseTimeUnits);
        ui.dumpOutput.value = searchResult.output;
        searchWindow.table = displayedTable(branch, foundSeed, searchResult.output);

        logWorkerSpeed("searcher worker", searchResult);

        if (shouldCorrectAutoTimer) applySearchResultAutoTimerCorrection(seed);

        appendLog("dump table ready");
        searchClient.terminate();
    } catch (err) {
        if (signal.aborted) return;
        console.error("run failed:", err);
        appendLog(err ? String(err) : "run failed");
        setSeedState("error");
    } finally {
        clients.forEach((client) => client.terminate());
        state.searchController = null;
        ui.runButton.disabled = false;
        updatePhaseOptions();
        updateAutoTimerButtons();
        const pending = state.pendingSearch;
        state.pendingSearch = null;
        if (pending?.battle) {
            // Drain the last observation even if the end cue arrived during this search.
            if (pending.battle === state.visionSearch && ui.actionInput.value === pending.rawInput) {
                ui.runButton.click();
            }
        } else if (pending && ui.actionInput.value.startsWith(pending.rawInput)) {
            runSearch(pending);
        }
    }
}

let pointerCooldownUntil = 0;

function initPointerSafety() {
    document.addEventListener("mouseenter", () => {
        state.shortcutPointerInsideWindow = true;
        pointerCooldownUntil = performance.now() + POINTER_COOLDOWN_MS;
    });
    document.addEventListener("mouseleave", () => {
        state.shortcutPointerInsideWindow = false;
    });
}

function applyAutoTimerToInput(perfNow = performance.now(), audioSeconds = null) {
    const fromAudio = audioSeconds !== null;
    const predictedSeconds = audioSeconds ?? computeAutoTimerAppliedSeconds(perfNow);
    if (predictedSeconds === null) return;
    const commandPrefix = /^\s*b(?:\s|$)/.test(ui.actionInput.value) ? "b " : "";
    const input = ui.actionInput.value;
    const suffix = fromAudio && !/^\s*(?:b\s+)?\d+\s+\d+\s+\d+(?:\s|$)/.test(input)
        ? input.replace(/^\s*b(?:\s|$)/, "").trim() : extractActionSuffix(input);
    const preciseTime = splitPreciseSeconds(predictedSeconds);
    const timeText = formatActionTime(preciseTime.wholeSeconds);
    ui.actionInput.value = `${commandPrefix}${timeText}${suffix ? ` ${suffix}` : " "}`;
    state.autoTimerAppliedPrefix = `${commandPrefix}${timeText} `;
    state.autoTimerLastUse = {
        perfNow,
        fromAudio,
        inputText: ui.actionInput.value,
        timeText,
        fractionDigits: preciseTime.fraction,
        inputTimeUnitsAtUse:
            BigInt(preciseTime.wholeSeconds * AUTO_TIMER_FRACTION_SCALE + preciseTime.fraction),
        preciseTimeUnitsAtUse:
            BigInt(preciseTime.wholeSeconds * AUTO_TIMER_FRACTION_SCALE + preciseTime.fraction)
            + offsetSecondsToTimeUnits(state.offsetSeconds),
        offsetSecondsAtUse: state.offsetSeconds
    };
    setAutoTimerFractionDigits(preciseTime.fraction, timeText);
    restartAutoTimerFractionHideTimer();
    if (!fromAudio) ui.actionInput.focus();
}

function applyVisionBattleFormatText(formatText, options = {}) {
    if (!ui.actionInput) {
        return false;
    }
    if (options.battleEmulator) {
        selectBattleEmulator(options.battleEmulator);
    }
    const formatted = String(formatText || "").trim();
    if (!formatted) {
        return false;
    }
    ui.actionInput.value = formatted;
    ui.actionInput.dispatchEvent(new Event("input", {bubbles: true}));
    focusActionInputAtTop();
    return true;
}

window.applyVisionBattleFormat = applyVisionBattleFormatText;

ui.emulatorSelect.addEventListener("change", (event) => {
    const value = event.target.value;
    if (value.startsWith("auto:")) {
        selectEmulatorByLabel(value);
    } else {
        setActiveEmulator(Number(value), {manual: true});
    }
});

ui.phaseMode.addEventListener("change", () => {
    localStorage.setItem(PHASE_MODE_STORAGE_KEY, ui.phaseMode.checked ? "auto" : "full");
    updatePhaseOptions();
});
ui.phaseFallback.addEventListener("change", () => {
    localStorage.setItem(PHASE_FALLBACK_STORAGE_KEY, ui.phaseFallback.checked ? "1" : "0");
});

ui.advancedPhase.addEventListener("change", () => {
    localStorage.setItem(ADVANCED_PHASE_STORAGE_KEY, ui.advancedPhase.checked ? "1" : "0");
});

function handleSearchRequest(event) {
    focusActionInputAtTop();
    // OCR uses runButton.click(); only user input should refresh a completed table.
    runSearch({manual: event.isTrusted});
}

ui.runButton.addEventListener("click", handleSearchRequest);

ui.actionInput.addEventListener("keydown", (event) => {
    if (event.key === "Enter" && !event.shiftKey) {
        event.preventDefault();
        handleSearchRequest(event);
    }
});

if (ui.autoTimerFractionInput) {
    ui.autoTimerFractionInput.addEventListener("input", () => {
        state.autoTimerFractionSourceTimeText = extractInputTimeText(ui.actionInput.value);
    });
}

if (ui.autoTimerStartButton) {
    ui.autoTimerStartButton.addEventListener("click", () => {
        if (state.autoTimerAnchor || state.running) return;
        startManualAutoTimer();
    });
}

if (ui.autoTimerUseButton) {
    ui.autoTimerUseButton.addEventListener("click", () => {
        applyAutoTimerToInput();
    });
}

if (ui.autoTimerResetButton) {
    ui.autoTimerResetButton.addEventListener("click", () => {
        if (!state.autoTimerAnchor || state.running) return;
        if (performance.now() < pointerCooldownUntil) {
            const message = t("autoTimerStatusUnsafe", "Pointer just re-entered the window. Wait {seconds}s and try again.");
            setAutoTimerStatusText(message.replace("{seconds}", POINTER_COOLDOWN_MS / 1000));
            return;
        }
        clearAutoTimerAnchor();
    });
}

ui.themeSelect.addEventListener("change", (event) => {
    applyTheme(event.target.value);
});

ui.langSelect.addEventListener("change", (event) => {
    applyLanguage(event.target.value);
});

ui.preloadToggle.addEventListener("change", (event) => {
    state.preload = event.target.checked;
    localStorage.setItem("dq9Preload", state.preload ? "1" : "0");
    if (state.preload && state.active) {
        const moduleUrl = new URL(state.active.module, window.location.href).toString();
        preloadModule(moduleUrl);
    }
});

if (ui.memoCopyMarkdown) {
    ui.memoCopyMarkdown.addEventListener("click", (event) => {
        event.preventDefault();
        if (!state.memoList.length) {
            return;
        }
        copyText(memoToMarkdown(state.memoList));
        appendLog("memo markdown copied");
    });
}

if (ui.memoCopyCsv) {
    ui.memoCopyCsv.addEventListener("click", (event) => {
        event.preventDefault();
        if (!state.memoList.length) {
            return;
        }
        copyText(memoToCsv(state.memoList));
        appendLog("memo csv copied");
    });
}

if (ui.memoTableBody) {
    ui.memoTableBody.addEventListener("click", (event) => {
        const timerButton = event.target.closest("[data-memo-field='internal-timer']");
        if (timerButton && !timerButton.disabled) {
            copyText(timerButton.textContent);
            appendLog(`internal timer copied: ${timerButton.textContent} s`);
            return;
        }
        const target = event.target.closest("a");
        if (!target) {
            return;
        }
        const inputId = target.dataset.copyInput;
        const urlId = target.dataset.copyUrl;
        if (!inputId && !urlId) {
            return;
        }
        event.preventDefault();
        const entry = state.memoList.find((item) => item.id === (inputId || urlId));
        if (!entry) {
            return;
        }
        if (inputId) {
            copyText(entry.input);
            appendLog("memo input copied");
        } else if (urlId) {
            copyText(buildOverrideUrl(entry));
            appendLog("memo url copied");
        }
    });

    ui.memoTableBody.addEventListener("input", (event) => {
        const target = event.target;
        if (!target.classList.contains("memo-note-input")) {
            return;
        }
        const entryId = target.dataset.memoId;
        const entry = state.memoList.find((item) => item.id === entryId);
        if (!entry) {
            return;
        }
        entry.memo = target.value;
        saveSeedMemos(state.memoList);
    });
}

if (ui.offsetSeconds) {
    ui.offsetSeconds.addEventListener("change", (event) => {
        setOffsetSeconds(event.target.value);
    });
}

if (ui.searchRangeSeconds) {
    ui.searchRangeSeconds.addEventListener("input", (event) => {
        if (SEARCH_RANGE_SECONDS_PARTIAL_PATTERN.test(event.target.value)) {
            return;
        }
        event.target.value = formatSearchRangeSeconds(state.searchRangeSeconds);
    });
    ui.searchRangeSeconds.addEventListener("change", (event) => {
        setSearchRangeSeconds(event.target.value);
    });
}

loadManifest();
initSettings();
initMemoLedger();
initShortcutSettings();
initPointerSafety();


let composing = false;

const vowelMap = {
    "あ": "a",
    "い": "i",
    "う": "u",
    "え": "e",
    "お": "o",
    "ア": "a",
    "イ": "i",
    "ウ": "u",
    "エ": "e",
    "オ": "o"
};

function normalizeActionInput(value) {
    // 1. 全角英数字などを半角へ
    let v = value.normalize("NFKC");

    // 2. 母音だけ名指し変換
    v = v.replace(/[あいうえおアイウエオ]/g, ch => vowelMap[ch]);

    return v;
}

ui.actionInput.addEventListener("compositionstart", () => {
    composing = true;
});

function handleActionInput(event) {
    ui.actionInput.value = normalizeActionInput(ui.actionInput.value);
    restoreAutoTimerFractionForInput(ui.actionInput.value);
    if (normalizeActionInput(event.data || "").includes(" ") && !parseInput(ui.actionInput.value).error) {
        runSearch({seedOnly: true});
    }
}

ui.actionInput.addEventListener("compositionend", (event) => {
    composing = false;
    handleActionInput(event);
});

ui.actionInput.addEventListener("input", (event) => {
    if (composing || event.isComposing) return;
    handleActionInput(event);
});

// テキスト選択は許可したまま、テキストのD&D（ドラッグで文字が移動/外部へD&D/ドロップで置換）だけ無効化する
function disableTextDnDForElement(el) {
    if (!el) return;

    // 既存機能を壊さないため、対象要素にだけ局所的に適用する
    el.addEventListener("dragstart", (event) => {
        // selection drag による「文字が移動する」挙動を止める
        event.preventDefault();
        event.stopPropagation();
    });

    // ドロップでtextareaの内容が置き換わる/挿入されるのを止める
    el.addEventListener("drop", (event) => {
        event.preventDefault();
        event.stopPropagation();
    });

    // drop を許可しない場合、dragover 側でも preventDefault しておくと安定する
    el.addEventListener("dragover", (event) => {
        event.preventDefault();
        event.stopPropagation();
    });
}

function initDisableTextDnD() {
    // 主要な textarea 類
    disableTextDnDForElement(ui.actionInput);
    disableTextDnDForElement(ui.dumpOutput);
    disableTextDnDForElement(ui.logOutput);

    // Seed Memo のメモ入力欄（動的生成）も対象にする（既存の input イベントとは競合しない）
    if (ui.memoTableBody) {
        ui.memoTableBody.addEventListener("dragstart", (event) => {
            const target = event.target;
            if (target && target.classList && target.classList.contains("memo-note-input")) {
                event.preventDefault();
                event.stopPropagation();
            }
        });
        ui.memoTableBody.addEventListener("drop", (event) => {
            const target = event.target;
            if (target && target.classList && target.classList.contains("memo-note-input")) {
                event.preventDefault();
                event.stopPropagation();
            }
        });
        ui.memoTableBody.addEventListener("dragover", (event) => {
            const target = event.target;
            if (target && target.classList && target.classList.contains("memo-note-input")) {
                event.preventDefault();
                event.stopPropagation();
            }
        });
    }
}

initDisableTextDnD();
