(() => {
    const ui = {
        status: document.getElementById("visionStatus"),
        cameraSelect: document.getElementById("visionCameraSelect"),
        inspectRate: document.getElementById("visionInspectRate"),
        permissionButton: document.getElementById("visionPermissionButton"),
        connectButton: document.getElementById("visionConnectButton"),
        detachButton: document.getElementById("visionDetachButton"),
        resetButton: document.getElementById("visionResetButton"),
        applyFormatButton: document.getElementById("visionApplyFormatButton"),
        video: document.getElementById("visionVideo"),
        overlay: document.getElementById("visionOverlay"),
        fpsValue: document.getElementById("visionFpsValue"),
        engine: document.getElementById("visionEngine"),
        bridgeStatus: document.getElementById("visionBridgeStatus"),
        encodedPayload: document.getElementById("visionEncodedPayload"),
        actionInput: document.getElementById("actionInput"),
        turnChip: document.getElementById("visionTurnChip"),
        historyColgroup: document.getElementById("visionHistoryColgroup"),
        historyHeaderRow: document.getElementById("visionHistoryHeaderRow"),
        historyBody: document.getElementById("visionHistoryBody"),
        historyEmpty: document.getElementById("visionHistoryEmpty"),
        historyScroll: document.getElementById("visionHistoryScroll"),
        historyActionColTemplate: document.getElementById("visionHistoryActionColTemplate"),
        historyActionHeaderTemplate: document.getElementById("visionHistoryActionHeaderTemplate"),
        historyActionCellTemplate: document.getElementById("visionHistoryActionCellTemplate"),
        resetDialog: document.getElementById("visionResetDialog"),
        resetCancel: document.getElementById("visionResetCancel"),
        resetConfirm: document.getElementById("visionResetConfirm"),
        messageText: document.getElementById("visionMessageText"),
        copyMarkdown: document.getElementById("visionCopyMarkdown"),
        copyCsv: document.getElementById("visionCopyCsv")
    };

    if (!ui.status || !ui.video || !ui.overlay) {
        return;
    }

    const BASE_WIDTH = 958;
    const BASE_HEIGHT = 718;
    const DEFAULT_TURN_ACTIONS = Object.freeze({
        enemyOdd: 2,
        enemyEven: 2,
        ally: 1
    });
    const MAX_HISTORY_ACTION_COLUMNS = 12;
    const overlayContext = ui.overlay.getContext("2d");
    overlayContext.imageSmoothingEnabled = false; // ★ 追加
    const processingCanvas = document.createElement("canvas");
    processingCanvas.width = BASE_WIDTH;
    processingCanvas.height = BASE_HEIGHT;
    const processingContext = processingCanvas.getContext("2d", {willReadFrequently: true});
    processingContext.imageSmoothingEnabled = false;

    function normalizeTurnActionCount(value, fallback, options = {}) {
        const min = options.min ?? 0;
        const parsed = Number.parseInt(value, 10);
        if (!Number.isFinite(parsed)) {
            return fallback;
        }
        return Math.min(MAX_HISTORY_ACTION_COLUMNS, Math.max(min, parsed));
    }

    function normalizeTurnActions(...sources) {
        let enemyOdd = DEFAULT_TURN_ACTIONS.enemyOdd;
        let enemyEven = DEFAULT_TURN_ACTIONS.enemyEven;
        let ally = DEFAULT_TURN_ACTIONS.ally;
        for (const source of sources) {
            if (!source || typeof source !== "object" || Array.isArray(source)) {
                continue;
            }
            const enemy = source.enemy && typeof source.enemy === "object" && !Array.isArray(source.enemy)
                ? source.enemy
                : source;
            enemyOdd = normalizeTurnActionCount(
                source.enemyOdd ?? source.odd ?? source.oddTurns ?? enemy.odd,
                enemyOdd
            );
            enemyEven = normalizeTurnActionCount(
                source.enemyEven ?? source.even ?? source.evenTurns ?? enemy.even,
                enemyEven
            );
            ally = normalizeTurnActionCount(source.ally, ally, {min: 1});
        }
        return {enemyOdd, enemyEven, ally};
    }

    function getTurnActionLimit(layout, turn) {
        const resolved = normalizeTurnActions(layout);
        const enemyActions = turn % 2 === 1 ? resolved.enemyOdd : resolved.enemyEven;
        return Math.max(1, enemyActions + resolved.ally);
    }

    function getTurnActionColumnCount(layout) {
        const resolved = normalizeTurnActions(layout);
        return Math.max(1, Math.min(MAX_HISTORY_ACTION_COLUMNS, Math.max(resolved.enemyOdd, resolved.enemyEven) + resolved.ally));
    }

    const state = {
        lang: document.documentElement.dataset.lang || "ja",
        statusKey: "visionStatusIdle",
        bridgeStatusKey: "visionBridgeIdle",
        stream: null,
        loopToken: 0,
        detached: false,
        reader: null,
        openingHud: null,
        lastVisionInput: "",
        lastFrameAt: 0,
        lastFpsAt: 0,
        processedFrames: 0,
        history: [],
        activeTurnActions: DEFAULT_TURN_ACTIONS,
        displayTurnActions: DEFAULT_TURN_ACTIONS,
        displayTurnIndex: 1,
        displayActionIndex: 0,
        historyActionColumnCount: getTurnActionColumnCount(DEFAULT_TURN_ACTIONS),
        turnIndex: 1,
        actionIndex: 0,
        becameActive: false,
        movementTimer: null,
        pendingDamage1: -1,
        pendingDamage1Enabled: false,
        pendingDamage2: -1,
        pendingDamage2Enabled: false,
        damageEdit: null,
        damageEditDeniedTimer: null
    };

    class BattleEmulatorBridge {
        send(snapshot) {
            const [h, m, s] = getBattleStartTime();
            const command = buildConsoleCommand(snapshot.history, h, m, s);
            const payload = {
                emulator: getOcrEmulator(),
                sentAt: new Date().toISOString(),
                currentTurn: snapshot.currentTurn,
                currentSlot: snapshot.currentSlot,
                command,
                history: snapshot.history
            };
            const encoded = encodeBridgePayload(payload);
            const formatted = command;
            syncVisionInput(command, payload.emulator);
            window.postMessage(
                {
                    type: "battle-emulator-vision-sync",
                    payload,
                    encoded,
                    formatted
                },
                "*"
            );
            return {
                encoded: formatted,
                key: "visionBridgeTurn"
            };
        }
    }

    function computeSourceRect(source) {
        const sourceWidth = source.videoWidth || source.naturalWidth || source.width || BASE_WIDTH;
        const sourceHeight = source.videoHeight || source.naturalHeight || source.height || BASE_HEIGHT;
        return {
            sourceWidth,
            sourceHeight,
            sourceX: 0,
            sourceY: 0,
            sourceCropWidth: BASE_WIDTH,
            sourceCropHeight: BASE_HEIGHT
        };
    }

    function drawProcessingFrame(source) {
        const rect = computeSourceRect(source);
        processingContext.clearRect(0, 0, BASE_WIDTH, BASE_HEIGHT);
        processingContext.imageSmoothingEnabled = false; // ★ 追加
        processingContext.drawImage(
            source,
            rect.sourceX,
            rect.sourceY,
            rect.sourceCropWidth,
            rect.sourceCropHeight,
            0,
            0,
            BASE_WIDTH,
            BASE_HEIGHT
        );
    }

    function getDictionary() {
        const config = window.APP_CONFIG || {};
        return config.i18n ? config.i18n[state.lang] : {};
    }

    function t(key, fallback) {
        const dictionary = getDictionary();
        return dictionary[key] || fallback;
    }

    function getHistoryActionHeaderLabel(index) {
        return t(`visionAct${index}`, state.lang === "ja" ? `行動${index}` : `Act ${index}`);
    }

    function getHistoryDamageHeaderLabel(index) {
        return t(`visionDamage${index}`, state.lang === "ja" ? `ダメージ${index}` : `Damage ${index}`);
    }

    function renderHistoryStructure(force = false) {
        const columnCount = Math.max(1, state.historyActionColumnCount || getTurnActionColumnCount(state.displayTurnActions));
        const currentCount = ui.historyHeaderRow
            ? ui.historyHeaderRow.querySelectorAll("[data-vision-action-header]").length
            : 0;
        if (!force && currentCount === columnCount) {
            ui.historyHeaderRow?.querySelectorAll("[data-vision-action-header]").forEach((cell, index) => {
                cell.textContent = getHistoryActionHeaderLabel(index + 1);
            });
            ui.historyHeaderRow?.querySelectorAll("[data-vision-damage-header]").forEach((cell, index) => {
                cell.textContent = getHistoryDamageHeaderLabel(index + 1);
            });
            return;
        }

        if (ui.historyColgroup && ui.historyActionColTemplate) {
            Array.from(ui.historyColgroup.children).forEach((child, index) => {
                if (index > 0) {
                    child.remove();
                }
            });
            for (let index = 0; index < columnCount; index += 1) {
                ui.historyColgroup.appendChild(ui.historyActionColTemplate.content.cloneNode(true));
            }
        }

        if (ui.historyHeaderRow && ui.historyActionHeaderTemplate) {
            Array.from(ui.historyHeaderRow.children).forEach((child, index) => {
                if (index > 0) {
                    child.remove();
                }
            });
            for (let index = 1; index <= columnCount; index += 1) {
                const fragment = ui.historyActionHeaderTemplate.content.cloneNode(true);
                const actionHeader = fragment.querySelector("[data-vision-action-header]");
                const damageHeader = fragment.querySelector("[data-vision-damage-header]");
                if (actionHeader) {
                    actionHeader.textContent = getHistoryActionHeaderLabel(index);
                }
                if (damageHeader) {
                    damageHeader.textContent = getHistoryDamageHeaderLabel(index);
                }
                ui.historyHeaderRow.appendChild(fragment);
            }
        }

        const table = ui.historyBody?.closest("table");
        if (table) {
            table.style.minWidth = `${72 + columnCount * 300}px`;
        }
    }

    function getActionDefinition(actionId) {
        return state.reader.profile?.actions[actionId];
    }

    function getActionLabel(actionId) {
        const action = getActionDefinition(actionId);
        if (!action) {
            return `#${actionId}`;
        }
        return action.names?.[state.lang] || action.names?.ja || action.names?.en || `#${actionId}`;
    }

    function setStatus(key) {
        state.statusKey = key;
        ui.status.textContent = t(key, key);
    }

    function setBridgeStatus(key, encoded) {
        state.bridgeStatusKey = key;
        ui.bridgeStatus.textContent = t(key, key);
        if (key === "visionBridgeTurn") {
            const blocked = state.history.find(entry => {
                const action = getActionDefinition(entry.actionId);
                return action?.historyOnly || (action?.targetNames && !entry.target) ||
                    (entry.damage < 0 && !action?.amountOptional);
            });
            if (blocked) {
                const label = `T${blocked.turn} / A${blocked.slot} ${getActionLabel(blocked.actionId)}`;
                const action = getActionDefinition(blocked.actionId);
                const reason = action?.historyOnly ? ["この入力形式では未対応", "unsupported by this input format"]
                    : action?.targetNames ? ["対象待ち", "waiting for target"] : ["数値待ち", "waiting for value"];
                ui.bridgeStatus.textContent = state.lang === "ja"
                    ? `${label}：${reason[0]}（直前まで反映）`
                    : `${label}: ${reason[1]} (earlier actions only)`;
            }
        }
        ui.encodedPayload.value = encoded || "";
    }

    function updateDetachButton() {
        window.whiteScreenTimer?.sync();
        if (!ui.detachButton) {
            return;
        }
        ui.detachButton.disabled = !state.stream || !state.reader;
        ui.detachButton.classList.toggle("run-button-secondary", !state.detached);
        ui.detachButton.dataset.i18n = state.detached ? "visionResume" : "visionDetach";
        ui.detachButton.textContent = t(ui.detachButton.dataset.i18n, state.detached ? "Resume Vision" : "Detach Vision");
    }

    function setVisionDetached(detached) {
        if (!state.stream || !state.reader || state.detached === detached) {
            updateDetachButton();
            return;
        }
        state.detached = detached;
        if (detached) {
            state.loopToken += 1;
            setStatus("visionStatusDetached");
        } else {
            state.lastFrameAt = 0;
            state.lastFpsAt = 0;
            state.processedFrames = 0;
            setStatus("visionStatusWatching");
            startLoop();
        }
        updateDetachButton();
    }

    function updateTurnChip() {
        ui.turnChip.textContent = `T${state.displayTurnIndex} / A${state.displayActionIndex + 1}`;
    }

    function isPointerUnsafe() {
        return state.becameActive;
    }

    function scheduleMovementSafety() {
        if (state.movementTimer !== null) {
            return;
        }
        state.movementTimer = window.setTimeout(() => {
            state.becameActive = false;
            state.movementTimer = null;
        }, 1500);
    }

    function initMovementSafety() {
        const throttled = throttle(() => {
            if (state.becameActive) {
                scheduleMovementSafety();
            }
        }, 200);
        window.addEventListener("mousemove", throttled);
        document.addEventListener("mouseenter", () => {
            state.becameActive = true;
            if (state.movementTimer !== null) {
                clearTimeout(state.movementTimer);
                state.movementTimer = null;
            }
            scheduleMovementSafety();
        });
        document.addEventListener("mouseleave", () => {
            blurActiveDamageInput();
        });
    }

    function throttle(fn, wait) {
        let lastTime = 0;
        return (...args) => {
            const now = Date.now();
            if (now - lastTime >= wait) {
                lastTime = now;
                fn(...args);
            }
        };
    }

    function drawOverlay(damageReadings) {
        overlayContext.clearRect(0, 0, BASE_WIDTH, BASE_HEIGHT);
        overlayContext.imageSmoothingEnabled = false;
        overlayContext.drawImage(processingCanvas, 0, 0, BASE_WIDTH, BASE_HEIGHT);
        const {x, y, w, h} = VisionNew.crop;
        overlayContext.strokeStyle = "rgba(230, 230, 230, 0.72)";
        overlayContext.strokeRect(x, y, w, h);
        for (const [key, reading] of Object.entries(damageReadings)) {
            const label = `${key}: ${reading.value}`;
            overlayContext.font = "13px Bahnschrift, sans-serif";
            overlayContext.fillStyle = "rgba(10, 30, 50, 0.78)";
            overlayContext.fillRect(x, y - 18, overlayContext.measureText(label).width + 10, 16);
            overlayContext.fillStyle = "rgba(100, 230, 255, 0.96)";
            overlayContext.fillText(label, x + 5, y - 5);
        }
    }

    function emptyHistorySlot() {
        return {actionId: null, detail: "", score: null, damage: null, sourceTurn: null, sourceSlot: null};
    }

    function emptyTurnRow(turn, slotCount = state.historyActionColumnCount) {
        return {
            turn,
            slots: Array.from({length: Math.max(1, slotCount)}, () => emptyHistorySlot())
        };
    }

    function getTurnRows() {
        // Drop unused columns on a roster reduction, but keep all recorded actions.
        let columnCount = getTurnActionColumnCount(state.displayTurnActions);
        state.history.forEach((entry) => {
            columnCount = Math.max(columnCount, entry.displaySlot || entry.slot || 1);
        });
        if (columnCount !== state.historyActionColumnCount) {
            state.historyActionColumnCount = columnCount;
            renderHistoryStructure(true);
        }
        const rows = [];
        state.history.forEach((entry) => {
            const displayTurn = entry.displayTurn || entry.turn;
            const displaySlot = entry.displaySlot || entry.slot;
            const index = Math.max(0, displayTurn - 1);
            if (!rows[index]) {
                rows[index] = emptyTurnRow(displayTurn, columnCount);
            }
            while (rows[index].slots.length < columnCount) {
                rows[index].slots.push(emptyHistorySlot());
            }
            rows[index].slots[displaySlot - 1] = {
                actionId: entry.actionId,
                detail: entry.detail,
                score: entry.score,
                damage: entry.damage,
                counterDamage: entry.counterDamage,
                target: entry.target,
                sourceTurn: entry.turn,
                sourceSlot: entry.slot
            };
        });
        return rows.filter(Boolean);
    }

    function moveToNextDisplayTurn() {
        state.displayTurnIndex += 1;
        state.displayActionIndex = 0;
    }

    function normalizeDisplayPointer() {
        while (state.displayActionIndex >= getTurnActionLimit(state.displayTurnActions, state.displayTurnIndex)) {
            moveToNextDisplayTurn();
        }
    }

    function advanceDisplayPointer() {
        state.displayActionIndex += 1;
        normalizeDisplayPointer();
    }

    function resetDisplayTurnState() {
        state.displayTurnActions = state.activeTurnActions || DEFAULT_TURN_ACTIONS;
        state.displayTurnIndex = 1;
        state.displayActionIndex = 0;
        state.historyActionColumnCount = getTurnActionColumnCount(state.displayTurnActions);
        renderHistoryStructure(true);
    }

    function createTurnActionLayoutFromApiInput(oddOrDefinition, even, ally) {
        if (oddOrDefinition && typeof oddOrDefinition === "object" && !Array.isArray(oddOrDefinition)) {
            return oddOrDefinition;
        }
        return {
            enemyOdd: oddOrDefinition,
            enemyEven: even,
            ally
        };
    }

    function resolveTurnActionApiOptions(oddOrDefinition, even, options) {
        if (options && typeof options === "object" && !Array.isArray(options)) {
            return options;
        }
        if (
            oddOrDefinition &&
            typeof oddOrDefinition === "object" &&
            !Array.isArray(oddOrDefinition) &&
            even &&
            typeof even === "object" &&
            !Array.isArray(even)
        ) {
            return even;
        }
        return {};
    }

    function setVisionTurnActionCounts(oddOrDefinition, even, ally = 1, options = {}) {
        const nextLayout = normalizeTurnActions(
            state.displayTurnActions || state.activeTurnActions,
            createTurnActionLayoutFromApiInput(oddOrDefinition, even, ally)
        );
        const apiOptions = resolveTurnActionApiOptions(oddOrDefinition, even, options);
        if (apiOptions.persistReset || apiOptions.resetBaseline || apiOptions.keepOnReset) {
            state.activeTurnActions = nextLayout;
        }
        state.displayTurnActions = nextLayout;
        normalizeDisplayPointer();
        // Removing an unspent action can end the turn without a new candidate.
        // Keep the bridge and pending-damage references on the same grid as the UI.
        state.turnIndex = state.displayTurnIndex;
        state.actionIndex = state.displayActionIndex;
        renderHistory();
        updateTurnChip();
        return {...nextLayout};
    }

    function syncEnemyActionCount() {
        const countFor = state.reader.enemyActionsForTurn;
        if (!countFor) return;
        const turn = state.turnIndex;
        const count = countFor(turn);
        if (count === state.displayTurnActions.enemyOdd && count === state.displayTurnActions.enemyEven) return;
        setVisionTurnActionCounts(count, count);
        if (turn !== state.turnIndex) {
            // A summon or an already-acted casualty can change next turn's count again.
            const next = countFor(state.turnIndex);
            if (next !== count) setVisionTurnActionCounts(next, next);
            sendHistory();
        }
    }

    function getScaledFpsTarget() {
        const parsed = Number.parseInt(ui.inspectRate.value, 10);
        return Math.min(12, Math.max(Number(ui.inspectRate.min), Number.isFinite(parsed) ? parsed : 3));
    }

    function updateFps(now) {
        state.processedFrames += 1;
        if (!state.lastFpsAt) {
            state.lastFpsAt = now;
            return;
        }
        const elapsed = now - state.lastFpsAt;
        if (elapsed >= 1000) {
            const fps = (state.processedFrames * 1000) / elapsed;
            ui.fpsValue.textContent = `${fps.toFixed(1)} fps`;
            state.lastFpsAt = now;
            state.processedFrames = 0;
        }
    }

    // Only herbs carry over. Each search replays from this battle's opening HUD.
    const initialSkeletonHerbs = 6;
    let skeletonHerbs = initialSkeletonHerbs;
    window.addEventListener("battle-auto-timer-change", () => {
        if (!window.battleAutoTimer.isRunning()) skeletonHerbs = initialSkeletonHerbs;
    });

    const statusCanvas = document.createElement("canvas");
    statusCanvas.width = VisionNew.statusCrop.w;
    statusCanvas.height = VisionNew.statusCrop.h;
    const statusContext = statusCanvas.getContext("2d", {willReadFrequently: true});

    function captureOpeningStatus(video, time) {
        const start = state.openingHud;
        if (!start || start.status || state.history.length) return;
        const {x, y, w, h} = VisionNew.statusCrop;
        if (video.videoWidth < x+w || video.videoHeight < y+h) return;
        statusContext.drawImage(video, x, y, w, h, 0, 0, w, h);
        const reading = VisionNew.readBattleStatus(statusContext.getImageData(0, 0, w, h).data);
        const previous = start.pending;
        if (!reading || (start.readLevel
            ? !Number.isInteger(reading.lv) || reading.lv < 25 || reading.lv > 47
            : reading.hp > 51 || reading.mp > 17)) {
            start.pending = null;
            return;
        }
        if (previous && time > previous.time && time - previous.time <= .35 &&
            reading.hp === previous.hp && reading.mp === previous.mp && (!start.readLevel || reading.lv === previous.lv)) {
            start.status = reading;
        }
        start.pending = {...reading, time};
    }

    function resetConsoleState({resetReader = true, clearActions = false} = {}) {
        window.resetVisionSearch?.({clearActions});
        if (clearActions) state.lastVisionInput = "";
        if (resetReader) state.reader?.reset();
        const branch = state.reader?.emulator?.branch;
        state.openingHud = ["gaikotu_new_arugo", "gaikotu_pair_new_arugo"].includes(branch)
            ? {herbs: skeletonHerbs} : branch === "hagure_new_arugo" ? {readLevel: true} : null;
        ui.messageText.textContent = "-";
        cancelDamageEdit();
        state.history = [];
        state.turnIndex = 1;
        state.actionIndex = 0;
        resetDisplayTurnState();
        state.pendingDamage1 = -1;
        state.pendingDamage1Enabled = false;
        state.pendingDamage2 = -1;
        state.pendingDamage2Enabled = false;
        renderHistory();
        updateTurnChip();
        setBridgeStatus("visionBridgeReady", "");
    }

    function getOcrBattleState() {
        return {
            turn: state.turnIndex,
            slot: state.actionIndex + 1,
            history: state.history.map(entry => ({...entry}))
        };
    }

    function updateEngineLabel() {
        const name = state.reader.profile?.bossName || VisionNew.battleThresholds[state.reader.scene]?.[0];
        const label = name ? `OCR · ${name}` : "OCR";
        ui.engine.textContent = state.reader.profile ? label : label +
            (state.lang === "ja" ? "・ルール未登録（表示のみ）" : " · preview only (no rules)");
    }

    function getOcrEmulator() {
        // A branch-level rule can serve multiple variants. Preserve the actual selection.
        const active = window.getVisionBattleEmulator?.();
        return state.reader.profile && VisionNew.getBoss(active) === state.reader.profile
            ? active : state.reader.emulator;
    }

    function initOcrReader() {
        state.reader = VisionNew.createBattleReader(window.getVisionBattleEmulator?.(), getOcrBattleState);
        state.activeTurnActions = normalizeTurnActions(state.reader.profile?.turnActions);
        resetConsoleState({resetReader: false});
        updateEngineLabel();
    }

    function startOcrBattle(entrance) {
        // The reader already switched rules and latched this entrance. Keep that latch.
        const target = getOcrEmulator();
        if (target && target !== window.getVisionBattleEmulator?.()) {
            window.selectVisionBattleEmulator?.(target.id || target.branch);
        }
        state.activeTurnActions = normalizeTurnActions(state.reader.profile?.turnActions);
        resetConsoleState({resetReader: false, clearActions: true});
        window.dispatchEvent(new CustomEvent("vision-battle-entrance", {detail: entrance}));
        updateEngineLabel();
    }

    function getHistoryActionText(slot) {
        if (!slot.actionId) return "";
        const label = getActionLabel(slot.actionId);
        const targets = getActionDefinition(slot.actionId)?.targetNames;
        if (targets) return `${label} → ${targets[slot.target] ?? '...'}`;
        if (slot.counterDamage == null) return label;
        const counter = state.lang === "ja" ? "反撃" : "Counter";
        return `${label} → ${counter} ${slot.counterDamage < 0 ? "..." : slot.counterDamage}`;
    }

    function getHistoryDamageText(slot) {
        if (typeof slot.damage === "number" && slot.damage >= 0) {
            return String(slot.damage);
        }
        return slot.actionId ? "..." : "";
    }

    function canEditHistoryDamage(slot) {
        const action = getActionDefinition(slot.actionId);
        return Boolean(
            action?.damage &&
            typeof slot.damage === "number" &&
            Number.isInteger(slot.sourceTurn) &&
            Number.isInteger(slot.sourceSlot)
        );
    }

    function normalizeDamageEditText(value) {
        return String(value || "").replace(/[０-９]/g, (char) =>
            String.fromCharCode(char.charCodeAt(0) - 0xfee0)
        );
    }

    function isValidDamageEditText(value) {
        if (!/^[0-9]+$/.test(value)) {
            return false;
        }
        return Number.isSafeInteger(Number(value));
    }

    function isAllowedDamageEditKey(event) {
        if (event.ctrlKey || event.metaKey) {
            return true;
        }
        if ([
            "Backspace",
            "Delete",
            "End",
            "Home",
            "ArrowLeft",
            "ArrowRight",
            "Tab"
        ].includes(event.key)) {
            return true;
        }
        return /^[0-9０-９]$/.test(event.key);
    }

    function blurActiveDamageInput() {
        const input = state.damageEdit?.input;
        if (input && typeof input.blur === "function") {
            input.blur();
        }
    }

    function flashDamageEditDeniedCursor() {
        document.body.classList.add("vision-damage-edit-denied");
        if (state.damageEditDeniedTimer !== null) {
            clearTimeout(state.damageEditDeniedTimer);
        }
        state.damageEditDeniedTimer = window.setTimeout(() => {
            document.body.classList.remove("vision-damage-edit-denied");
            state.damageEditDeniedTimer = null;
        }, 2000);
    }

    function cancelDamageEdit(input = state.damageEdit?.input) {
        if (!input || state.damageEdit?.input !== input) {
            return;
        }
        const cell = input.closest("[data-vision-field='damage']");
        const originalValue = state.damageEdit.originalValue;
        state.damageEdit = null;
        input.blur();
        input.value = originalValue;
        input.readOnly = true;
        input.hidden = true;
        cell?.removeAttribute("data-vision-damage-editing");
    }

    function clearPendingDamageForManualEdit(turn, slotIndex) {
        const pendingSlotRef = (slotIndex << 12) | (turn - 1);
        if (state.pendingDamage1 === pendingSlotRef) {
            clearPendingDamageConfirmation("damage1");
        }
        if (state.pendingDamage2 === pendingSlotRef) {
            clearPendingDamageConfirmation("damage2");
        }
    }

    function commitDamageEdit(input = state.damageEdit?.input) {
        if (!input || state.damageEdit?.input !== input) {
            return;
        }
        const edit = state.damageEdit;
        const cell = input.closest("[data-vision-field='damage']");
        const normalized = normalizeDamageEditText(input.value);
        state.damageEdit = null;
        input.readOnly = true;
        input.hidden = true;
        cell?.removeAttribute("data-vision-damage-editing");
        if (!isValidDamageEditText(normalized)) {
            flashDamageEditDeniedCursor();
            input.value = edit.originalValue;
            return;
        }
        const turn = edit.turn;
        const slot = edit.slot;
        const entry = state.history.find((item) => item.turn === turn && item.slot === slot);
        if (!entry || !getActionDefinition(entry.actionId)?.damage) {
            flashDamageEditDeniedCursor();
            input.value = edit.originalValue;
            return;
        }
        const damage = Number(normalized);
        clearPendingDamageForManualEdit(turn, slot - 1);
        updateHistoryDamage(turn, slot - 1, damage);
    }

    function beginDamageEdit(cell) {
        if (!cell || cell.dataset.visionEditableDamage !== "true" || isPointerUnsafe()) {
            return;
        }
        const input = cell.querySelector("[data-vision-damage-input]");
        if (!input) {
            return;
        }
        if (state.damageEdit?.input === input) {
            return;
        }
        if (state.damageEdit?.input) {
            blurActiveDamageInput();
            return;
        }
        const originalValue = normalizeDamageEditText(input.value || cell.textContent || "");
        input.value = originalValue;
        input.hidden = false;
        input.readOnly = false;
        cell.dataset.visionDamageEditing = "true";
        state.damageEdit = {
            input,
            originalValue,
            turn: Number.parseInt(cell.dataset.visionTurn || "", 10),
            slot: Number.parseInt(cell.dataset.visionSlot || "", 10)
        };
        input.focus({preventScroll: true});
        input.select();
    }

    function handleDamageEditKeydown(event) {
        const input = event.target;
        if (!input.matches?.("[data-vision-damage-input]")) {
            return;
        }
        if (event.key === "Enter") {
            event.preventDefault();
            input.blur();
            return;
        }
        if (event.key === "Escape") {
            event.preventDefault();
            cancelDamageEdit(input);
            return;
        }
        if (isPointerUnsafe() || !isAllowedDamageEditKey(event)) {
            event.preventDefault();
            flashDamageEditDeniedCursor();
            cancelDamageEdit(input);
        }
    }

    function handleDamageEditInput(event) {
        const input = event.target;
        if (!input.matches?.("[data-vision-damage-input]")) {
            return;
        }
        const normalized = normalizeDamageEditText(input.value);
        if (/[^0-9]/.test(normalized)) {
            flashDamageEditDeniedCursor();
            cancelDamageEdit(input);
            return;
        }
        if (input.value !== normalized) {
            input.value = normalized;
        }
    }

    function handleDamageEditFocusout(event) {
        const input = event.target;
        if (input.matches?.("[data-vision-damage-input]")) {
            commitDamageEdit(input);
        }
    }

    function historyToMarkdown() {
        const rows = getTurnRows();
        if (!rows.length) return "";
        const columnCount = Math.max(1, state.historyActionColumnCount || rows[0]?.slots.length || 1);
        const headerCells = ["Turn"];
        for (let index = 1; index <= columnCount; index += 1) {
            headerCells.push(getHistoryActionHeaderLabel(index), getHistoryDamageHeaderLabel(index));
        }
        const header = `| ${headerCells.join(" | ")} |`;
        const sep = `| ${headerCells.map(() => "---").join(" | ")} |`;
        const lines = rows.map((row) => {
            const cells = row.slots.map((slot) => `${getHistoryActionText(slot)} | ${getHistoryDamageText(slot)}`);
            return `| T${row.turn} | ${cells.join(" | ")} |`;
        });
        return [header, sep, ...lines].join("\n");
    }

    function historyToCsv() {
        const rows = getTurnRows();
        if (!rows.length) return "";
        const columnCount = Math.max(1, state.historyActionColumnCount || rows[0]?.slots.length || 1);
        const headerCells = ["Turn"];
        for (let index = 1; index <= columnCount; index += 1) {
            headerCells.push(getHistoryActionHeaderLabel(index), getHistoryDamageHeaderLabel(index));
        }
        const header = headerCells.join(",");
        const lines = rows.map((row) => {
            const cells = row.slots.flatMap((slot) => [getHistoryActionText(slot), getHistoryDamageText(slot)]);
            return [`T${row.turn}`, ...cells].join(",");
        });
        return [header, ...lines].join("\n");
    }

    function renderHistory() {
        if (state.damageEdit) {
            return;
        }
        renderHistoryStructure();
        ui.historyBody.innerHTML = "";
        const rows = getTurnRows();
        if (!rows.length) {
            if (ui.applyFormatButton) {
                ui.applyFormatButton.disabled = true;
            }
            ui.historyEmpty.hidden = false;
            ui.historyScroll.hidden = true;
            return;
        }
        if (ui.applyFormatButton) {
            ui.applyFormatButton.disabled = !buildConsoleCommand();
        }
        ui.historyEmpty.hidden = true;
        ui.historyScroll.hidden = false;
        rows.forEach((rowData) => {
            const row = document.createElement("tr");
            const turnCell = document.createElement("td");
            turnCell.textContent = `T${rowData.turn}`;
            row.appendChild(turnCell);
            rowData.slots.forEach((slot, index) => {
                const fragment = ui.historyActionCellTemplate
                    ? ui.historyActionCellTemplate.content.cloneNode(true)
                    : document.createDocumentFragment();
                let actionCell = fragment.querySelector?.("[data-vision-field='action']");
                let damageCell = fragment.querySelector?.("[data-vision-field='damage']");
                if (!actionCell || !damageCell) {
                    actionCell = document.createElement("td");
                    damageCell = document.createElement("td");
                    fragment.append(actionCell, damageCell);
                }
                actionCell.textContent = getHistoryActionText(slot);
                actionCell.title = slot.detail || "";
                actionCell.dataset.visionActionIndex = String(index + 1);
                const damageText = getHistoryDamageText(slot);
                const damageValue = damageCell.querySelector?.("[data-vision-damage-value]");
                const damageInput = damageCell.querySelector?.("[data-vision-damage-input]");
                if (damageValue && damageInput) {
                    damageValue.textContent = damageText;
                    damageInput.value = damageText;
                    damageInput.hidden = true;
                    damageInput.readOnly = true;
                } else {
                    damageCell.textContent = damageText;
                }
                damageCell.dataset.visionActionIndex = String(index + 1);
                if (canEditHistoryDamage(slot)) {
                    damageCell.dataset.visionEditableDamage = "true";
                    damageCell.dataset.visionTurn = String(slot.sourceTurn);
                    damageCell.dataset.visionSlot = String(slot.sourceSlot);
                    damageCell.tabIndex = 0;
                    damageCell.title = t(
                        "visionDamageEditHint",
                        state.lang === "ja" ? "クリックしてダメージを修正" : "Click to correct damage"
                    );
                } else {
                    damageCell.dataset.visionEditableDamage = "false";
                    damageCell.removeAttribute("data-vision-turn");
                    damageCell.removeAttribute("data-vision-slot");
                    damageCell.removeAttribute("tabindex");
                    damageCell.removeAttribute("title");
                }
                row.append(actionCell, damageCell);
            });
            ui.historyBody.appendChild(row);
        });
        const el = ui.historyScroll;
        const isAtBottom = el.scrollHeight - el.scrollTop - el.clientHeight < 30;
        if (isAtBottom) {
            el.scrollTop = el.scrollHeight;
        }
    }

    // Only read the input prefix. Recognition does not depend on a timer anchor.
    const battleTimePrefix = /^(?:b\s+)?(\d+\s+\d+\s+\d+|\?\s+\?\s+\?|#\s+#\s+#)(?:\s+|$)/;
    function getBattleStartTime() {
        const prefix = ui.actionInput?.value.trim().match(battleTimePrefix);
        return prefix ? prefix[1].split(/\s+/) : ["?", "?", "?"];
    }

    function syncVisionInput(command, emulator) {
        const input = ui.actionInput;
        if (!command || !input) return;
        if (input.value !== command) {
            // Allow time-only edits, but never replace manually entered actions.
            const current = input.value.trim().replace(battleTimePrefix, "");
            if (current && current !== state.lastVisionInput.replace(battleTimePrefix, "")) return;
            input.value = command;
            state.lastVisionInput = command;
            input.dispatchEvent(new Event("input", {bubbles: true}));
        }
        window.requestVisionSearch?.(command, emulator);
    }

    function buildConsoleCommand(historyEntries = state.history, h, m, s) {
        if (h === undefined && m === undefined && s === undefined) {
            [h, m, s] = getBattleStartTime();
        }
        const command = state.reader.profile?.encode?.(historyEntries, h, m, s,
            state.reader.enemyActionsForTurn, state.reader.formationBranch, state.openingHud?.status) || "";
        if (state.openingHud?.herbs == null || !command) return command;
        const {herbs, status} = state.openingHud;
        const stats = status ? `hp=${status.hp} mp=${status.mp} ` : "";
        return command.replace(battleTimePrefix, `$&herbs=${herbs} ${stats}`);
    }

    function getDamageChannel(actionId) {
        const action = getActionDefinition(actionId);
        return action?.damage === "total" ? 2 : action?.damage || action?.displayDamage ? 1 : 0;
    }

    function updateHistoryDamage(turn, slotIndex, damage) {
        const entry = state.history.find((item) => item.turn === turn && item.slot === slotIndex + 1);
        if (!entry) {
            return;
        }
        entry.damage = damage;
        renderHistory();
        sendHistory();
    }

    function sendHistory() {
        const bridge = new BattleEmulatorBridge();
        const sync = bridge.send({
            currentTurn: state.turnIndex,
            currentSlot: state.actionIndex + 1,
            history: state.history.map((item) => ({
                turn: item.turn,
                slot: item.slot,
                actionId: item.actionId,
                actionLabel: getActionLabel(item.actionId),
                detail: item.detail,
                damage: item.damage,
                target: item.target
            }))
        });
        setBridgeStatus(sync.key, sync.encoded);
    }

    function resolvePendingDamage(encodedIndex, damage) {
        if (encodedIndex < 0) {
            return;
        }
        const turn = encodedIndex & 0xfff;
        const slotIndex = (encodedIndex >> 12) & 0xf;
        updateHistoryDamage(turn + 1, slotIndex, damage);
    }

    function clearPendingDamageConfirmation(key) {
        if (key === "damage1") {
            state.pendingDamage1 = -1;
            state.pendingDamage1Enabled = false;
        } else if (key === "damage2") {
            state.pendingDamage2 = -1;
            state.pendingDamage2Enabled = false;
        }
    }

    function handlePendingDamages(matches, damageReadings, nextActionDetected) {
        const entry = state.history.at(-1);
        // Only the current action can acquire a target. A later result for a
        // covering escort must not overwrite the original selection.
        if (matches.spellTarget && entry && !entry.target && getActionDefinition(entry.actionId)?.targetNames) {
            entry.target = matches.spellTarget;
            renderHistory();
            sendHistory();
        }
        // A counter is a result of the enemy's action, not another turn slot
        // or a damage token. Only its own following value belongs here.
        if (!state.pendingDamage1Enabled) {
            if (entry?.counterDamage === -1 && !nextActionDetected) {
                const missed = matches.main && !matches.main.counter;
                if (missed || damageReadings.damage1) {
                    entry.counterDamage = missed ? 0 : damageReadings.damage1.value;
                    renderHistory();
                }
            }
            return;
        }
        const action = getActionDefinition(entry.actionId);
        // A pending heal must never consume a later hit, guard or miss.
        const healing = action.damage === 'heal';
        const guarded = !healing && matches.main;
        if (guarded?.counter && !action.ally) entry.counterDamage = -1;
        // Only specific multi-hit actions can show a single result without 合計.
        const reading = healing ? damageReadings.heal : state.pendingDamage2Enabled
            ? damageReadings.damage2 ?? (action.allowSingle ? damageReadings.damage1 : null)
            : damageReadings.damage1;
        if (!reading && !guarded) return;
        const ref = state.pendingDamage1;
        clearPendingDamageConfirmation("damage1");
        clearPendingDamageConfirmation("damage2");
        if (!guarded && reading.target) entry.target = reading.target;
        if (!guarded && reading.average && action.averageId) entry.actionId = action.averageId;
        resolvePendingDamage(ref, guarded ? 0 : reading.value);
    }

    function acceptCandidate(candidate) {
        if (!candidate) return;
        // A confirmed つうこん follows the attack announcement. Keep its
        // original turn, slot and pending damage instead of adding a new action.
        if (candidate.replaces != null && state.pendingDamage1Enabled) {
            const entry = state.history.at(-1);
            if (entry?.actionId === candidate.replaces && entry.damage < 0) {
                entry.actionId = candidate.actionId;
                entry.detail = candidate.detail;
                // A failed confusion attack cancels the announced strike;
                // don't assign the next enemy hit to this pending slot.
                if (!getDamageChannel(candidate.actionId)) {
                    clearPendingDamageConfirmation('damage1');
                    clearPendingDamageConfirmation('damage2');
                    entry.damage = 0;
                }
                updateHistoryDamage(entry.turn, entry.slot - 1, entry.damage);
                return;
            }
        }
        const pendingSlotRef = (state.actionIndex << 12) | (state.turnIndex - 1);
        const damageChannel = getDamageChannel(candidate.actionId);
        state.pendingDamage1 = damageChannel === 1 || damageChannel === 2 ? pendingSlotRef : -1;
        state.pendingDamage2 = damageChannel === 2 ? pendingSlotRef : -1;
        state.pendingDamage1Enabled = damageChannel === 1 || damageChannel === 2;
        state.pendingDamage2Enabled = damageChannel === 2;
        appendHistoryAction(candidate, damageChannel);
    }

    function appendHistoryAction(candidate, damageChannel) {
        normalizeDisplayPointer();
        const entry = {
            turn: state.turnIndex,
            slot: state.actionIndex + 1,
            displayTurn: state.displayTurnIndex,
            displaySlot: state.displayActionIndex + 1,
            actionId: candidate.actionId,
            detail: candidate.detail,
            score: candidate.score,
            damage: damageChannel ? -1 : 0
        };
        state.history.push(entry);
        // Charge accepted actions, never proposed tactics, OCR damage updates or retries.
        if (state.openingHud?.herbs != null && entry.actionId === 23) skeletonHerbs = Math.max(0, skeletonHerbs - 1);
        advanceDisplayPointer();

        const limit = getTurnActionLimit(state.displayTurnActions, state.turnIndex);
        if (state.actionIndex + 1 >= limit) {
            state.actionIndex = 0;
            state.turnIndex += 1;
        } else {
            state.actionIndex += 1;
        }

        renderHistory();
        updateTurnChip();
        sendHistory();
    }

    function encodeBridgePayload(payload) {
        const json = JSON.stringify(payload);
        const bytes = utf8Encode(json);
        return base64UrlEncode(bytes);
    }

    function utf8Encode(text) {
        const bytes = [];
        for (let index = 0; index < text.length; index += 1) {
            let codePoint = text.codePointAt(index);
            if (codePoint > 0xffff) {
                index += 1;
            }
            if (codePoint <= 0x7f) {
                bytes.push(codePoint);
            } else if (codePoint <= 0x7ff) {
                bytes.push(0xc0 | (codePoint >> 6), 0x80 | (codePoint & 0x3f));
            } else if (codePoint <= 0xffff) {
                bytes.push(
                    0xe0 | (codePoint >> 12),
                    0x80 | ((codePoint >> 6) & 0x3f),
                    0x80 | (codePoint & 0x3f)
                );
            } else {
                bytes.push(
                    0xf0 | (codePoint >> 18),
                    0x80 | ((codePoint >> 12) & 0x3f),
                    0x80 | ((codePoint >> 6) & 0x3f),
                    0x80 | (codePoint & 0x3f)
                );
            }
        }
        return bytes;
    }

    function base64UrlEncode(bytes) {
        const alphabet = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789-_";
        let output = "";
        for (let index = 0; index < bytes.length; index += 3) {
            const a = bytes[index] ?? 0;
            const b = bytes[index + 1] ?? 0;
            const c = bytes[index + 2] ?? 0;
            const triple = (a << 16) | (b << 8) | c;
            output += alphabet[(triple >> 18) & 0x3f];
            output += alphabet[(triple >> 12) & 0x3f];
            output += index + 1 < bytes.length ? alphabet[(triple >> 6) & 0x3f] : "";
            output += index + 2 < bytes.length ? alphabet[triple & 0x3f] : "";
        }
        return output;
    }

    async function populateCameras() {
        if (!navigator.mediaDevices || !navigator.mediaDevices.enumerateDevices) {
            throw new Error("media devices unavailable");
        }
        const devices = await navigator.mediaDevices.enumerateDevices();
        const cameras = devices.filter((device) => device.kind === "videoinput");
        ui.cameraSelect.innerHTML = "";
        cameras.forEach((camera, index) => {
            const option = document.createElement("option");
            option.value = camera.deviceId;
            option.textContent = camera.label || `camera-${index + 1}`;
            ui.cameraSelect.appendChild(option);
        });

        // ここを追加
        const obsCamera = cameras.find((camera) =>
            camera.label.toLowerCase().includes("obs virtual camera")
        );
        if (obsCamera) {
            ui.cameraSelect.value = obsCamera.deviceId;
        }

        if (!cameras.length) {
            const option = document.createElement("option");
            option.value = "";
            option.textContent = "camera unavailable";
            ui.cameraSelect.appendChild(option);
        }
    }

    async function requestCameraPermission() {
        ui.permissionButton.disabled = true;
        try {
            const stream = await navigator.mediaDevices.getUserMedia({
                audio: false,
                video: {width: {ideal: BASE_WIDTH}, height: {ideal: BASE_HEIGHT}}
            });
            stream.getTracks().forEach((track) => track.stop());
            await populateCameras();
            setStatus("visionStatusReady");
        } catch (error) {
            setStatus("visionStatusError");
            console.error("camera permission error:", error);
        } finally {
            ui.permissionButton.disabled = false;
        }
    }

    async function connectCamera() {
        ui.connectButton.disabled = true;
        try {
            const whiteDebugOnly = new URLSearchParams(location.search).has("whiteDebug");
            const deviceId = ui.cameraSelect.value;
            const constraints = {
                audio: false,
                video: deviceId
                    ? {deviceId: {exact: deviceId}, width: {ideal: 1920}, height: {ideal: 1080}}
                    : {width: {ideal: 1920}, height: {ideal: 1080}}
            };
            if (state.stream) {
                state.stream.getTracks().forEach((track) => track.stop());
                state.stream = null;
            }
            state.detached = false;
            updateDetachButton();
            const stream = await navigator.mediaDevices.getUserMedia(constraints);
            state.stream = stream;
            ui.video.srcObject = stream;
            await ui.video.play();
            await populateCameras();
            if (whiteDebugOnly) {
                setStatus("visionStatusWatching");
                window.whiteScreenTimer?.sync(true);
                return;
            }
            state.reader?.reset();
            updateEngineLabel();
            state.lastFrameAt = 0;
            state.lastFpsAt = 0;
            state.processedFrames = 0;
            setBridgeStatus("visionBridgeReady", ui.encodedPayload.value);
            setStatus("visionStatusWatching");
            updateDetachButton();
            startLoop();
        } catch (error) {
            console.error("camera connection failed:", error);
            if (state.stream) {
                state.stream.getTracks().forEach((track) => track.stop());
                state.stream = null;
            }
            state.detached = false;
            ui.video.srcObject = null;
            if (error && error.name === "AbortError") {
                setStatus("visionStatusIdle");
                setBridgeStatus("visionBridgeIdle", "");
                return;
            }
            setStatus("visionStatusError");
            setBridgeStatus("visionBridgeIdle", "");
        } finally {
            ui.connectButton.disabled = false;
            updateDetachButton();
        }
    }

    function readPixels({x, y, w, h}) {
        return processingContext.getImageData(x, y, w, h).data;
    }

    function startLoop() {
        state.loopToken += 1;
        const token = state.loopToken;
        const runFrame = (now, mediaTime) => {
            if (token !== state.loopToken || !state.stream || !state.reader || state.detached) {
                return;
            }
            const targetInterval = 1000 / getScaledFpsTarget();
            // Retain fractional frame time (e.g. 12 checks/s on a 30fps camera).
            // Re-anchor after a stall instead of trying to process missed frames.
            const elapsed = now - state.lastFrameAt;
            if (!state.lastFrameAt || elapsed + 1 >= targetInterval) {
                state.lastFrameAt = !state.lastFrameAt || elapsed >= 2*targetInterval
                    ? now : state.lastFrameAt + targetInterval;
                try {
                    drawProcessingFrame(ui.video);
                    const healing = state.pendingDamage1Enabled && getActionDefinition(state.history.at(-1)?.actionId)?.damage === 'heal';
                    const message = state.reader.readFrame(readPixels(VisionNew.crop), mediaTime,
                        healing ? readPixels(VisionNew.healCrop) : null);
                    if (message.entrance) startOcrBattle(message.entrance);
                    if (state.openingHud?.herbs != null) {
                        const branch = state.reader.formationBranch;
                        if (branch && branch !== state.openingHud.formation) {
                            state.openingHud.formation = branch;
                            window.selectVisionBattleEmulator?.(branch);
                            updateEngineLabel();
                        }
                        // The second announcement may extend this turn before it rolls over.
                        if (message.candidate) syncEnemyActionCount();
                    }
                    if (!message.candidate) captureOpeningStatus(ui.video, mediaTime);
                    ui.messageText.textContent = message.text || "-";
                    drawOverlay(message.damageReadings);
                    handlePendingDamages(message.matches, message.damageReadings, Boolean(message.candidate));
                    acceptCandidate(message.candidate);
                    syncEnemyActionCount();
                    if (message.memoEnded) window.freezeVisionMemo?.();
                } catch (error) {
                    console.error("vision OCR error:", error);
                    setStatus("visionStatusError");
                    return;
                }
                updateFps(now);
            }
            queueLoop(runFrame);
        };
        queueLoop(runFrame);
    }

    function queueLoop(callback) {
        if ("requestVideoFrameCallback" in HTMLVideoElement.prototype) {
            ui.video.requestVideoFrameCallback((_, meta) => callback(
                meta.expectedDisplayTime || performance.now(), meta.mediaTime ?? ui.video.currentTime
            ));
        } else {
            window.requestAnimationFrame(now => callback(now, ui.video.currentTime));
        }
    }

    function syncLanguage() {
        state.lang = document.documentElement.dataset.lang || "ja";
        updateEngineLabel();
        setStatus(state.statusKey);
        setBridgeStatus(state.bridgeStatusKey, ui.encodedPayload.value);
        updateDetachButton();
        renderHistory();
    }

    function openResetDialog() {
        if (state.becameActive) {
            scheduleMovementSafety();
        }
        ui.resetDialog.hidden = false;
    }

    function closeResetDialog() {
        ui.resetDialog.hidden = true;
    }

    function initEvents() {
        ui.permissionButton.addEventListener("click", () => {
            requestCameraPermission();
        });
        ui.connectButton.addEventListener("click", () => {
            connectCamera();
        });
        ui.detachButton?.addEventListener("click", () => {
            if (isPointerUnsafe()) {
                scheduleMovementSafety();
                return;
            }
            setVisionDetached(!state.detached);
        });
        ui.resetButton.addEventListener("click", () => {
            openResetDialog();
        });
        window.addEventListener("vision-emulator-change", () => {
            // Selecting the detected boss also fires this event synchronously.
            if (state.reader.profile && state.reader.profile === VisionNew.getBoss(window.getVisionBattleEmulator?.())) return;
            initOcrReader();
        });
        ui.resetCancel.addEventListener("click", () => {
            closeResetDialog();
        });
        ui.resetConfirm.addEventListener("click", () => {
            closeResetDialog();
            resetConsoleState({clearActions: true});
        });
        navigator.mediaDevices?.addEventListener?.("devicechange", () => {
            populateCameras().catch((error) => {
                console.error("camera list refresh failed:", error);
            });
        });
        ui.copyMarkdown?.addEventListener("click", (event) => {
            event.preventDefault();
            if (!state.history.length) return;
            const text = historyToMarkdown();
            if (typeof copyText === "function") copyText(text);
        });
        ui.copyCsv?.addEventListener("click", (event) => {
            event.preventDefault();
            if (!state.history.length) return;
            const text = historyToCsv();
            if (typeof copyText === "function") copyText(text);
        });
        ui.applyFormatButton?.addEventListener("click", () => {
            const [h, m, s] = getBattleStartTime();
            const formatText = buildConsoleCommand(state.history, h, m, s);
            if (!formatText.trim()) {
                return;
            }
            if (typeof window.applyVisionBattleFormat === "function") {
                const target = getOcrEmulator();
                const applied = window.applyVisionBattleFormat(formatText, {
                    battleEmulator: target?.id || target?.branch
                });
                if (applied) state.lastVisionInput = formatText;
            }
        });
        ui.historyBody?.addEventListener("click", (event) => {
            const cell = event.target.closest?.("[data-vision-field='damage']");
            if (cell && ui.historyBody.contains(cell)) {
                beginDamageEdit(cell);
            }
        });
        ui.historyBody?.addEventListener("keydown", (event) => {
            if (event.target.matches?.("[data-vision-damage-input]")) {
                handleDamageEditKeydown(event);
                return;
            }
            const cell = event.target.closest?.("[data-vision-field='damage']");
            if (cell && (event.key === "Enter" || event.key === " ")) {
                event.preventDefault();
                beginDamageEdit(cell);
            }
        });
        ui.historyBody?.addEventListener("input", handleDamageEditInput);
        ui.historyBody?.addEventListener("focusout", handleDamageEditFocusout);
        window.addEventListener("blur", () => {
            blurActiveDamageInput();
        });
        const observer = new MutationObserver(() => {
            syncLanguage();
        });
        observer.observe(document.documentElement, {
            attributes: true,
            attributeFilter: ["data-lang"]
        });
    }

    async function init() {
        window.whiteScreenTimer?.attach({
            video: ui.video,
            isActive: () => Boolean(state.stream && !state.detached),
            getRect: () => computeSourceRect(ui.video)
        });
        window.setVisionTurnActionCounts = setVisionTurnActionCounts;
        window.getVisionTurnActionCounts = () => ({...(state.displayTurnActions || DEFAULT_TURN_ACTIONS)});
        initOcrReader();
        if (ui.applyFormatButton) {
            ui.applyFormatButton.disabled = true;
        }
        updateDetachButton();
        initMovementSafety();
        initEvents();
        try {
            if (navigator.mediaDevices?.getUserMedia) {
                setStatus("visionStatusIdle");
            }
            await populateCameras();
            if (new URLSearchParams(location.search).has("whiteDebug")) {
                await connectCamera();
            }
        } catch (error) {
            console.error("initial camera list load failed:", error);
            setStatus("visionStatusIdle");
        }
    }

    init();
})();
