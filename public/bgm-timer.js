(() => {
    'use strict';
    const timer = window.battleAutoTimer;
    const input = document.getElementById('bgmInput');
    const toggle = document.getElementById('bgmToggle');
    const level = document.getElementById('bgmLevel');
    const status = document.getElementById('bgmStatus');
    // Signed ms from matched onset to the first InitRandom write to 0x02385f0c.
    // v9 means, start delays 0/11/23/37/84 F, A 3F on/off except for metals.
    // Key by OCR scene, not WASM availability. See DQ9_BGM_TIMING.csv.
    const meanBossLagMs = 1062.7; // Audio-only fallback: mean of the original 24 v9 scenes.
    const bossLagMs = new Map([
        ['burudoga', 1227.1], ['reokonn', 1346.7], ['yo2', 1245.0],
        ['bilyouma', 1144.5], ['zilyadama', 1267.4], ['nusisama1', 1251.6],
        // v10 nusisama2.dst, same five delays: 1425.7–1431.7 ms to the first write.
        ['nusisama2', 1427.9],
        ['zuo', 1147.2], ['anonn', 1294.4], ['silyarumana', 2078.3],
        ['isinobanninn', 2046.5], ['erusionn', 1268.3], ['gadonnko', 1147.3],
        ['gureinaru', 1330.6], ['goreonn', 1139.7], ['gerunikku1', 1333.5],
        ['gilyumei1', 1144.5], ['ganasadai1', 1145.5], ['ganasadai2', 1251.2],
        ['erugiosu1', 1133.4], ['goreonn2', -748.0], ['gerunikku2', -723.8],
        ['gilyumei2', -745.0], ['baruborosu', 1393.9], ['erugiosu', 1384.6],
        // v10 バラモス.dst, same five delays: first write precedes onset by 742.7–748.6 ms.
        ['barabosu', -745.6]
    ]);
    // Normal battle music alone is not enough to identify a timed encounter.
    const encounterLagMs = new Map([
        // 初戦（スライム＋ズッキーニャ）：BGM開始からC初回書き込みまで、入力待ち0/11/23/37/84Fの平均。
        ['slime', 1392.2],
        // 東塔：Lv6・Lv6皮のぼうし・Lv7の各1体/2体、移動開始0～32F（4F刻み）の54戦平均。
        ['gaikotu', -259.8],
        // メタル3種はBT（0x02108D20）をずらし、単体で各32回の平均を採用。
        // 上入力開始は0～64Fの偶数（53Fの検証と同じ戦闘フレームになる52Fを除外）。
        // 暗転の差はシード初期化後に生じるため、補正に加算しない。
        ['metaru', -264.0],     // 単体：暗転77～78F
        // メタルブラザーズ1体・2体：81F（約1354ms）、ベホイミスライム同伴：83F（約1387ms）。
        ['metalBros', -285.5],
        // はぐれメタル1体・2体：78F（約1304ms）、おどるほうせき同伴：81F（約1354ms）。
        ['liquidMetal', -258.6],
        ['killerArmor', 1130.4], ['naitoritti', 1261.1], ['wingDevil', -713.1]
    ]);
    const encounterMaxAgeMs = 40_000;
    let session = null;
    let generation = 0;

    function label(element, key, suffix = '') {
        element.dataset.i18n = suffix ? '' : key;
        element.textContent = t(key, key) + suffix;
    }

    function showError(error) {
        label(status, error.name === 'NotAllowedError' ? 'bgmDenied' : 'bgmError');
    }

    function controls(busy = false) {
        input.disabled = toggle.disabled = busy;
        label(toggle, session ? 'bgmStop' : 'bgmStart');
    }

    function release(stream) {
        stream?.getTracks().forEach(track => track.stop());
    }

    // Listing devices does not request permission. Refresh labels once the
    // actual detection stream is open, without opening a second stream.
    async function refreshInputs() {
        if (!navigator.mediaDevices?.enumerateDevices) return;
        const id = generation;
        try {
            const devices = await navigator.mediaDevices.enumerateDevices();
            if (id !== generation) return;
            const selected = input.value;
            input.replaceChildren(input.options[0]);
            for (const device of devices) {
                if (device.kind !== 'audioinput' || !device.deviceId || device.deviceId === 'default') continue;
                input.add(new Option(device.label || `Input ${input.length}`, device.deviceId));
            }
            input.value = selected;
            if (input.selectedIndex < 0) input.selectedIndex = 0;
        } catch (error) {
            console.warn('Audio input list unavailable:', error);
        }
    }

    function stop() {
        generation++;
        const old = session;
        session = null;
        if (old) {
            old.node?.disconnect();
            old.source?.disconnect();
            release(old.stream);
            void old.context.close();
        }
        level.value = 0;
        status.removeAttribute('data-i18n');
        status.textContent = '';
        controls();
    }

    function waiting() {
        if (!session) return;
        session.pending = null;
        label(status, timer.isRunning() ? 'bgmListening' : 'bgmWaiting');
    }

    function applySample({sample, score}, lagMs) {
        const result = timer.applyAudioFrame(sample, lagMs);
        if (!result) return label(status, 'bgmSkipped');
        label(status, 'bgmRaw',
            ` ${result.time.replaceAll(' ', ':')}.${result.fraction} · ${score.toFixed(2)}`);
    }

    function expired({sample}) {
        return performance.now() - sample.onset >= encounterMaxAgeMs;
    }

    function discardPending() {
        // A boss sample was already applied; keep its status if no OCR arrives.
        if (session.pending.kind === 'encounter') waiting();
        else session.pending = null;
    }

    function onEntrance({detail}) {
        // The first confirmed entrance consumes the sample, even for a different enemy.
        const pending = session?.pending;
        if (!pending) return;
        const lags = pending.kind === 'encounter' ? encounterLagMs : bossLagMs;
        if (expired(pending) || !lags.has(detail)) return discardPending();
        session.pending = null;
        const lagMs = lags.get(detail);
        if (lagMs !== pending.provisionalLagMs) applySample(pending, lagMs);
    }

    async function start() {
        const id = ++generation;
        controls(true);
        try {
            const context = new AudioContext({latencyHint: 'interactive'});
            const current = session = {context};
            const fail = () => {
                if (session !== current) return;
                stop();
                label(status, 'bgmError');
            };
            await context.resume();
            if (id !== generation) return;
            await context.audioWorklet.addModule('bgm-worklet.js');
            if (id !== generation) return;
            const audio = {echoCancellation: false, noiseSuppression: false, autoGainControl: false};
            if (input.value) audio.deviceId = {exact: input.value};
            const stream = await navigator.mediaDevices.getUserMedia({audio, video: false});
            if (id !== generation) return release(stream);
            current.stream = stream;
            void refreshInputs();
            stream.getAudioTracks()[0].addEventListener('ended', fail);
            const node = current.node = new AudioWorkletNode(context, 'battle-bgm', {numberOfOutputs: 0});
            node.onprocessorerror = fail;
            node.port.onmessage = ({data}) => {
                if (session !== current) return;
                if ('peak' in data) {
                    level.value = Math.sqrt(data.peak);
                    if (current.pending && expired(current.pending)) discardPending();
                    return;
                }
                if (!timer.isRunning() || context.state !== 'running') return;
                // Convert the start sample (not the message delivery time) to
                // the same monotonic clock as manual and white-screen starts.
                const onset = performance.now() - (context.currentTime - data.onset) * 1000;
                current.pending = null;
                const sample = timer.sampleAudioFrame(onset);
                if (!sample) return label(status, 'bgmSkipped');
                const pending = current.pending = {sample, kind: data.kind, score: data.score};
                if (data.kind === 'encounter') return label(status, 'bgmPending');
                // Audio-only users still get an immediate estimate. OCR can later
                // distinguish a rematch or replace a stale emulator selection.
                const selected = window.getVisionBattleEmulator?.();
                // A scene-specific fingerprint (Baramos) takes precedence over the selection.
                // Both Gyumei fights share one branch but have distinct variant IDs.
                pending.provisionalLagMs = bossLagMs.get(data.kind)
                    ?? bossLagMs.get(selected?.id?.split('_')[0])
                    ?? bossLagMs.get(selected?.branch?.split('_')[0]) ?? meanBossLagMs;
                applySample(pending, pending.provisionalLagMs);
            };
            current.source = context.createMediaStreamSource(stream);
            current.source.connect(node);
            controls();
            waiting();
        } catch (error) {
            if (id !== generation) return;
            stop();
            showError(error);
        }
    }

    void refreshInputs();
    navigator.mediaDevices?.addEventListener('devicechange', refreshInputs);
    input.addEventListener('change', () => {
        if (session) {
            stop();
            void start();
        }
    });
    toggle.addEventListener('click', () => session ? stop() : start());
    window.addEventListener('battle-auto-timer-change', waiting);
    window.addEventListener('vision-battle-entrance', onEntrance);
    window.addEventListener('pagehide', stop);
})();
