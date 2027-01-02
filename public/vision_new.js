'use strict';
// DQ9 battle message reader. No camera, DOM or template matcher required.
const VisionNew = (() => {
    function pop(v) {
        v -= (v >>> 1) & 0x55555555;
        v = (v & 0x33333333) + ((v >>> 2) & 0x33333333);
        return (((v + (v >>> 4)) & 0x0f0f0f0f) * 0x01010101) >>> 24;
    }
    function equal(a, b) {
        if (!a || a.length !== b.length) return false;
        for (let i = 0; i < a.length; i++) if (a[i] !== b[i]) return false;
        return true;
    }
    // Public classifier: foreground counts in 2x2 blocks, not the source bitmaps.
    function signature(cols, x, out) {
        let i = 0;
        for (let j=x; j<x+12; j+=2) {
            let a = cols[j], b = cols[j+1];
            for (let k=0; k<6; k++, a>>>=2, b>>>=2) out[i++] = pop(a&3)+pop(b&3);
        }
        return out;
    }
    class BattleSet {
        constructor(table) {
            this.chars = Object.keys(table);
            this.idx = new Map(this.chars.map((ch,i) => [ch,i]));
            this.size = this.chars.length;
            this.ink = new Uint8Array(this.size);
            this.features = new Uint8Array(36*this.size);
            this.query = new Uint8Array(36);
            this.chars.forEach((ch,i) => {
                if (!/^[0-4]{36}$/.test(table[ch])) throw Error('特徴辞書が不正です');
                for (let j=0;j<36;j++) {
                    const value = Number(table[ch][j]);
                    this.features[36*i+j] = value;
                    this.ink[i] += value;
                }
            });
        }
        nearest(cols, x, count, allowed) {
            const q = signature(cols, x, this.query);
            let best = -1, dist = 145;
            const ids = allowed || this.chars;
            for (let a=0; a<ids.length; a++) {
                const i = allowed ? ids[a] : a;
                if (Math.abs(this.ink[i]-count) >= dist) continue;
                let d = 0;
                for (let k=0, off=i*36; k<36 && d<dist; k++) d += Math.abs(this.features[off+k]-q[k]);
                if (d < dist) {dist = d; best = i; if (!dist) break;}
            }
            if (best < 0) return null;
            const sum = count + this.ink[best];
            return {idx:best, char:this.chars[best], x, dist, iou:(sum-dist)/(sum+dist)};
        }
    }
    // Optional local G12B reference dictionary, used to label the training samples.
    class Dictionary {
        constructor(buffer) {
            const data = new DataView(buffer);
            if (data.byteLength < 12 || data.getUint32(0) !== 0x47313242 || data.getUint32(4,true) !== 1)
                throw Error('G12B 辞書（glyphs12.bin）を指定してください');
            this.size = data.getUint32(8,true);
            if (!this.size || this.size > 65535 || data.byteLength !== 12 + this.size * 28) throw Error('辞書サイズが不正です');
            this.chars = [];
            this.idx = new Map();
            this.words = new Uint32Array(this.size * 6);
            this.ink = new Uint8Array(this.size);
            this.index = Array.from({length:6}, () => new Map());
            this.seen = new Uint32Array(this.size);
            this.serial = 0;
            for (let i = 0; i < this.size; i++) {
                const offset = 12 + i * 28;
                const ch = String.fromCodePoint(data.getUint32(offset,true));
                this.chars.push(ch);
                this.idx.set(ch, i);
                for (let j = 0; j < 6; j++) {
                    const v = data.getUint32(offset + 4 + 4*j,true);
                    if (v > 0xffffff) throw Error('辞書の列データが不正です');
                    this.words[i*6+j] = v;
                    this.ink[i] += pop(v);
                    const index = this.index[j];
                    if (!index.has(v)) index.set(v, []);
                    index.get(v).push(i);
                }
            }
        }
        column(i,x) { return (this.words[i*6 + (x>>1)] >>> ((x&1)*12)) & 4095; }
        // Six 24-bit inverted indices. With <=5 errors at least one pair is identical.
        nearest(cols, start, count, allowed) {
            const w = this.words, q = new Uint32Array(6);
            const lists = [];
            for (let j = 0; j < 6; j++) {
                const x = start + j*2;
                q[j] = cols[x] | (cols[x+1] << 12);
                const list = this.index[j].get(q[j]);
                if (list) lists.push(list);
            }
            if (++this.serial > 0xffffffff) {this.seen.fill(0); this.serial = 1;}
            let best = -1, dist = 145;
            const tryId = i => {
                if (this.seen[i] === this.serial || !this.ink[i]) return;
                this.seen[i] = this.serial;
                if (Math.abs(this.ink[i]-count) >= dist) return;
                const k = i*6;
                let d = pop(q[2]^w[k+2]) + pop(q[3]^w[k+3]);
                if (d >= dist) return;
                d += pop(q[1]^w[k+1]) + pop(q[4]^w[k+4]);
                if (d >= dist) return;
                d += pop(q[0]^w[k]) + pop(q[5]^w[k+5]);
                if (d < dist) {dist = d; best = i;}
            };
            if (allowed) {
                for (const i of allowed) tryId(i);
            } else {
                for (const list of lists) {
                    for (const i of list) {tryId(i); if (!dist) break;}
                    if (!dist) break;
                }
                if (dist > 5) for (let i = 0; i < this.size; i++) tryId(i);
            }
            if (best < 0) return null;
            const sum = count + this.ink[best];
            return {idx:best, char:this.chars[best], x:start, dist, iou:(sum-dist)/(sum+dist)};
        }
    }
    // One scan covers the two 12px message lines in the upper-left 960x720 capture.
    const crop = {x:64,y:568,w:864,h:136};
    // Approximate head area only; the digits can move and scale within it.
    const healCrop = {x:400,y:48,w:160,h:208};
    const pitch = 3.75, width = 216;
    // Bottom screen to the right of the battle (OBS origin 960,0). The HUD
    // uses bold 6x8 digits, not the message font. As for battle text, keep
    // only 2x2 ink counts, zero-padded to the classifier's 12x12 window.
    const statusCrop = {x:992, y:84, w:224, h:152};
    const statusDigits = new BattleSet({
        0:'344300200200344300000000000000000000', 1:'300000444400000000000000000000000000',
        2:'301400213200330400000000000000000000', 3:'302300220200344300000000000000000000',
        4:'344000323200223200000000000000000000', 5:'442300220200214300000000000000000000',
        6:'344300220200314300000000000000000000', 7:'400000213400431000000000000000000000',
        8:'334300220200334300000000000000000000', 9:'341300202200344300000000000000000000'
    });
    const statusLabels = new BattleSet({
        HP:'232000020000222000222000220000220000', MP:'322000121000222000222000220000220000'
    });
    // The small Lv row has its own 7px digits on an 8px grid.
    const levelDigits = new BattleSet({
        0:'122000200200222100000000000000000000', 1:'000000322100000000000000000000000000',
        2:'110100202200220200000000000000000000', 3:'101000210200222100000000000000000000',
        4:'012000112000223100000000000000000000', 5:'211000220200222100000000000000000000',
        6:'122000220200212100000000000000000000', 7:'100000202100320000000000000000000000',
        8:'112000220200222100000000000000000000', 9:'111000220200232100000000000000000000'
    });
    const levelLabel = new BattleSet({Lv:'222000002000020000022000000000000000'});
    function readBattleStatus(pixels, channels=4) {
        const {x,y,w,h} = statusCrop;
        if (pixels.length !== w*h*channels) return null;
        const cols = new Uint16Array(12);
        let best = Infinity, result = null;
        let dx, dy, score;
        function sampleCell(left, top, width, height) {
            let ink = 0;
            cols.fill(0);
            for (let j=0; j<height; j++) {
                const row = Math.floor((top+j+.5)*pitch) - y + dy;
                for (let i=0; i<width; i++) {
                    const col = Math.floor((left+i+.5)*pitch) + 960 - x + dx;
                    const k = (row*w+col)*channels;
                    // White or yellow text on the dark status panel.
                    if (pixels[k]+pixels[k+1] > 340) {
                        cols[i] |= 1 << j;
                        ink++;
                    }
                }
            }
            return ink;
        }
        function labelDistance(top, index) {
            const ink = sampleCell(12,top,12,6);
            return statusLabels.nearest(cols,0,ink,[index])?.dist ?? Infinity;
        }
        function numberAt(top) {
            let value = 0, started = false;
            for (const left of [36,46,56]) {
                const ink = sampleCell(left,top,6,8);
                if (!started && left !== 56 && ink <= 1) continue;
                const digit = statusDigits.nearest(cols,0,ink);
                // The closest pair (6/8) is three counts apart.
                if (!digit || digit.dist > 1 || (!started && left !== 56 && digit.char === '0')) return null;
                score += digit.dist;
                value = value*10 + Number(digit.char);
                started = true;
            }
            return value;
        }
        function levelAt() {
            const ink = sampleCell(39,26,8,6);
            if (levelLabel.nearest(cols,0,ink).dist > 1) return null;
            let value = 0;
            for (const left of [48,56]) {
                const ink = sampleCell(left,25,7,7);
                const digit = levelDigits.nearest(cols,0,ink);
                // Some pairs differ by only two block counts; require an exact match.
                if (digit.dist) return null;
                value = value*10 + Number(digit.char);
            }
            return value;
        }
        // Both labels and all digits must fit the same OBS alignment.
        for (dy=-5; dy<=5; dy++) for (dx=-5; dx<=7; dx++) {
            score = labelDistance(37,0);
            if (score > 3 || score > best) continue;
            score += labelDistance(53,1);
            if (score > 5 || score > best) continue;
            const hp = numberAt(35), mp = numberAt(51);
            if (!hp || mp === null || score > best) continue;
            const lv = levelAt();
            if (score < best) result = lv === null ? {hp,mp} : {hp,mp,lv};
            else if (hp !== result?.hp || mp !== result?.mp) result = null;
            else if (lv !== null) {
                if (result.lv === undefined) result.lv = lv;
                else if (result.lv !== lv) result.lv = null;
            }
            best = score;
        }
        return result;
    }
    // D-uw5B9n3_8: calibrated from the entrance, lit floor and dimmed attack
    // frames. Keys are emulator branch prefixes, not action definitions.
    // [display name, dim below (0..255), lit stroke, lit overlap, dim stroke, dim overlap]
    // Stroke/overlap thresholds are fractions of the local background-to-white range.
    const battleThresholds = {
        slime:       ['スライム＋ズッキーニャ', 100, .55, .51, .55, .51],
        burudoga:    ['ブルドーガ',          118, .48, .68, .54, .50],
        reokonn:     ['なぞの黒騎士',         85, .44, .48, .52, .48],
        yo2:         ['妖女イシュダル',       80, .63, .53, .52, .48],
        bilyouma:    ['病魔パンデルム',       96, .60, .51, .53, .49],
        zilyadama:   ['魔神ジャダーマ',      135, .46, .58, .54, .50],
        nusisama1:   ['ぬしさま',            128, .43, .64, .62, .51],
        // v10 rematch: background levels around 150 on the lit floor, 74–90 during attacks.
        nusisama2:   ['ぬしさま',            116, .70, .57, .73, .63],
        isinobanninn:['石の番人',             99, .51, .56, .54, .48],
        zuo:         ['妖毒虫ズオー',         86, .56, .53, .52, .49],
        anonn:       ['アノン',               43, .53, .52, .55, .50],
        silyarumana: ['呪幻師シャルマナ',     93, .55, .55, .53, .50],
        erusionn:    ['魔教師エルシオン',     81, .50, .51, .54, .49],
        gadonnko:    ['大怪像ガドンゴ',       86, .51, .51, .55, .50],
        gureinaru:   ['グレイナル',           87, .52, .52, .50, .47],
        goreonn:     ['ゴレオン将軍',         63, .54, .50, .53, .49],
        gerunikku1:  ['ゲルニック将軍',       74, .55, .51, .54, .49],
        gilyumei1:   ['ギュメイ将軍',        105, .50, .53, .54, .49],
        ganasadai1:  ['暗黒皇帝ガナサダイ',   40, .49, .47, .48, .45],
        ganasadai2:  ['暗黒皇帝ガナサダイ',   53, .50, .48, .50, .46],
        erugiosu1:   ['堕天使エルギオス',    127, .43, .70, .53, .50],
        erugiosu:    ['堕天使エルギオス',     84, .56, .52, .52, .48],
        gilyumei2:   ['ギュメイ将軍',        106, .55, .54, .53, .50],
        goreonn2:    ['ゴレオン将軍',        103, .56, .52, .70, .51],
        baruborosu:  ['闇竜バルボロス',       99, .50, .55, .54, .50],
        // v10 バラモス.dst: floor around 76–98, spell and breath effects around 18–46.
        barabosu:    ['バラモス',              58, .69, .54, .59, .43],
        gaikotu:     ['がいこつ',              90, .55, .51, .55, .51],
        metaru:      ['メタルスライム',       96, .60, .51, .53, .49], // Same floor as Panderm.
        metalBros:   ['メタルブラザーズ',     80, .55, .30, .53, .48],
        liquidMetal: ['はぐれメタル',        127, .51, .54, .54, .49],
        killerArmor: ['キラーアーマー',      100, .55, .51, .55, .51],
        // Entrance-only scenes for timed story encounters with normal battle music.
        naitoritti:  ['ナイトリッチ',        100, .55, .51, .55, .51],
        wingDevil:   ['ウィングデビル',      100, .55, .51, .55, .51],
        early:       ['メラゴースト',        176, .48, .68, .53, .56], // 00:27, cyan tiles
        gerunikku2:  ['ゲルニック将軍',      163, .47, .58, .54, .51]
    };
    function sceneForBranch(branch) {
        if (branch === 'kira_ama_new_arugo') return battleThresholds.killerArmor;
        if (branch === 'hagure_new_arugo') return battleThresholds.liquidMetal;
        const key = typeof branch==='string' ? branch.split('_')[0] : '';
        return Object.hasOwn(battleThresholds,key) ? battleThresholds[key] : null;
    }
    // Sample the margins above, between and below the two text lines. A
    // median keeps white lettering and isolated effects out of the dim switch.
    function backgroundLevel(pixels, channels) {
        const levels = new Uint8Array(3*Math.ceil(crop.w/16));
        let n = 0;
        for (const y of [3,63,128]) for (let x=0; x<crop.w; x+=16) {
            const i = (y*crop.w+x)*channels;
            levels[n++] = (pixels[i]+pixels[i+1]+pixels[i+2])/3;
        }
        return levels.sort()[n>>1];
    }
    // Detect the entire entrance independently of the previous boss's mask.
    // The fixed crop starts at x=0; there is a 9-cell gap after が.
    const sceneKeys = new Map(Object.entries(battleThresholds).map(([key,scene])=>[scene,key]));
    const entranceNames = [...new Set(Object.values(battleThresholds)
        .filter(scene => scene !== battleThresholds.slime).map(([name])=>name))];
    function entranceName(dict, cols) {
        if (inkAt(cols,0)<3) return null;
        for (const name of entranceNames) {
            const line = name+'があらわれた！';
            let score = 0;
            for (let i=0; i<line.length; i++) {
                const x = i*12 + (i>name.length ? 9 : 0);
                const g = dict.nearest(cols,x,inkAt(cols,x),[dict.idx.get(line[i])]);
                if (!g || g.iou<.50) {score=0; break;}
                score += g.iou;
            }
            if (score/line.length>=.72) return name;
        }
        return null;
    }
    function sceneForEntrance(lines, selected, pixels, channels, dict, layout) {
        // Only the scripted opening encounter uses this party and enemy order.
        if (lines.includes('スライムがあらわれた！') && lines.includes('ズッキーニャがあらわれた！')) {
            return battleThresholds.slime;
        }
        // The first Gernick battle announces the escorts and the boss on separate lines.
        if (lines.includes('てっこうまじんがあらわれた！') && lines.includes('ゲルニック将軍があらわれた！')) {
            return battleThresholds.gerunikku1;
        }
        const joined = lines.join('');
        // The bright first-battle floor can hide the final punctuation.
        const name = joined === 'ぬしさまがあらわれた' ? 'ぬしさま'
            : entranceNames.find(n => lines.includes(n+'があらわれた！') || joined === n+'があらわれた！')
            || (pixels && (entranceName(dict, sample(pixels,channels,1,{layout}))
                || entranceName(dict, sample(pixels,channels,0,{layout}))));
        if (!name) return null;
        const matches = Object.values(battleThresholds).filter(([n])=>n===name);
        if (matches.length<2) return matches[0];
        if (!pixels) return matches.includes(selected) ? selected : matches[0];
        // A rematch can follow the first battle without a manual branch change.
        // Use the floor during the entrance, not the previously selected boss.
        let r=0, g=0, b=0, count=0;
        for (let i=0; i<pixels.length; i+=channels*113) {
            r+=pixels[i]; g+=pixels[i+1]; b+=pixels[i+2]; count++;
        }
        const t = battleThresholds;
        switch (name) {
            case 'ぬしさま':
                // (G-B)/(G-R) is about .6 on the green floor and .2 on the blue rematch floor.
                // Keep the manual selection when the capture lacks colour contrast.
                if (g-r < 20*count) return matches.includes(selected) ? selected : t.nusisama1;
                return g-b < .4*(g-r) ? t.nusisama2 : t.nusisama1;
            case 'ゴレオン将軍': return b>r ? t.goreonn2 : t.goreonn;
            case 'ゲルニック将軍': return g>r ? t.gerunikku2 : t.gerunikku1;
            case 'ギュメイ将軍': return r-b>25*count ? t.gilyumei2 : t.gilyumei1;
            case '暗黒皇帝ガナサダイ': return g>70*count ? t.ganasadai2 : t.ganasadai1;
            case '堕天使エルギオス': return g>130*count ? t.erugiosu1 : t.erugiosu;
        }
    }
    function grid(pixels, channels, rect, xStart, yStart, w, h, opts) {
        const bits = new Uint8Array(w*h);
        const {step=pitch, dx=0, dy=0} = opts.layout ?? {};
        const x0 = xStart*step - rect.x + dx + (opts.dx ?? -0.25);
        const y0 = yStart*step - rect.y + dy + (opts.dy || 0);
        const min = opts.light ?? 180;
        const maxS = opts.sat ?? 0.46;
        for (let y = 0; y < h; y++) {
            const sy = Math.floor(y0 + (y+.5)*step - .5);
            if (sy<0 || sy+1>=rect.h) continue;
            for (let x = 0; x < w; x++) {
                const sx = Math.floor(x0 + (x+.5)*step - .5);
                if (sx<0 || sx+1>=rect.w) continue;
                const i = (sy*rect.w+sx)*channels;
                const k = i + rect.w*channels;
                const r = pixels[i]+pixels[k]+pixels[i+channels]+pixels[k+channels];
                const g = pixels[i+1]+pixels[k+1]+pixels[i+channels+1]+pixels[k+channels+1];
                const b = pixels[i+2]+pixels[k+2]+pixels[i+channels+2]+pixels[k+channels+2];
                const v = Math.max(r,g,b);
                if (v >= min*4 && Math.min(r,g,b) >= v*(1-maxS)) bits[y*w+x] = 1;
            }
        }
        return bits;
    }
    function columns(bits,w,y0) {
        const cols = new Uint16Array(w);
        for (let y=0; y<12; y++) for (let x=0; x<w; x++) cols[x] |= bits[(y+y0)*w+x] << y;
        return cols;
    }
    // Fitted on both recordings by tools/learn-vision-ink.py. Three 3x3
    // kernels (brightness, chroma, within-dot diagonal gradient), then bias.
    // The shadow is strong evidence unless the next stroke covers it.
    const burudogaInk = [
        [11.657,0.428,-5.951,0.699,51.909,3.916,-10.802,1.66,-32.176,
         3.286,-0.205,2.981,-0.981,-11.15,-9.169,1.641,-7.574,-12.385,
         3.284,-9.089,-9.759,-6.746,2.844,9.333,-5.471,16.225,-13.335,-5913.729],
        [8.497,-15.349,-10.883,-9.999,85.768,-9.714,-5.536,-14.068,-9.91,
         4.061,-5.624,6.334,1.94,-18.484,-2.099,8.158,-3.428,2.546,
         1.137,-18.622,1.177,-6.716,22.883,6.641,-0.512,-5.527,-19.882,-4700.892]
    ];
    function classifyInk(gray, chroma, slope, w, filters, light) {
        const cols = new Uint16Array(w-1);
        for (let x=w-2; x>=0; x--) {
            for (let y=1; y<12; y++) {
                const f = filters[(cols[x+1] >> (y+1)) & 1];
                let score = f[27] - (light-180)*f[4], j = 0;
                for (let dy=-1; dy<=1; dy++) for (let dx=-1; dx<=1; dx++, j++) {
                    const i = (y+dy)*w + Math.max(0,x+dx);
                    score += gray[i]*f[j] + chroma[i]*f[j+9] + slope[i]*f[j+18];
                }
                if (score > 0) cols[x] |= 1<<y;
            }
        }
        return cols;
    }
    // Battle text casts a one-cell shadow down and right. Keep a border for
    // that shadow, including the last stroke of the last character.
    function sample(pixels, channels, row, opts={}) {
        const w = width+1, h = 13;
        const scene = opts.scene;
        const dim = scene && (opts.dim ?? (backgroundLevel(pixels,channels)<scene[1]));
        // On Hexagoon's lit floor the cyan tiles can be brighter than the
        // compressed white strokes. Keep their colour separate from the shadow.
        const filters = scene === battleThresholds.burudoga && !dim ? burudogaInk : null;
        const gray = new Float32Array(w*h);
        const chroma = filters && new Float32Array(w*h), slope = filters && new Float32Array(w*h);
        const means = !filters && new Float32Array(w), hist = !filters && new Uint16Array(256);
        const {step=pitch, dx=0, dy=0} = opts.layout ?? {};
        const x0 = 22*step - crop.x + dx + (opts.dx ?? -.25);
        const y0 = (154+18*row)*step - crop.y + dy + (opts.dy ?? 0);
        for (let y=0; y<h; y++) {
            const sy = Math.floor(y0 + (y+.5)*step - .5);
            for (let x=0; x<w; x++) {
                const sx = Math.floor(x0 + (x+.5)*step - .5);
                const i = (sy*crop.w+sx)*channels, k = i+crop.w*channels;
                const r = pixels[i]+pixels[i+channels]+pixels[k]+pixels[k+channels];
                const g = pixels[i+1]+pixels[i+channels+1]+pixels[k+1]+pixels[k+channels+1];
                const b = pixels[i+2]+pixels[i+channels+2]+pixels[k+2]+pixels[k+channels+2];
                const level = (r+g+b)/12;
                gray[y*w+x] = level;
                if (filters) {
                    chroma[y*w+x] = (Math.max(r,g,b)-Math.min(r,g,b))/4;
                    const end = k+channels;
                    slope[y*w+x] = (pixels[i]+pixels[i+1]+pixels[i+2]-pixels[end]-pixels[end+1]-pixels[end+2])/3;
                } else {
                    means[x] += level/h;
                    hist[Math.round(level)]++;
                }
            }
        }
        if (filters) return classifyInk(gray, chroma, slope, w, filters, opts.light ?? 180);
        // Estimate the tonal range independently for each line and frame.
        // Trim the tails so a few highlights or dark specks don't set the scale.
        let lo=0, hi=255, n=0;
        while (lo<255 && (n+=hist[lo]) < w*h*.03) lo++;
        n=0;
        while (hi>0 && (n+=hist[hi]) < w*h*.009) hi--;
        const range = hi-lo, drop = Math.max(25,.34*range);
        const bias = ((opts.light ?? 180)-180)/255;
        const cutRatio = (scene ? scene[dim ? 4 : 2] : .55) + bias;
        const overlapRatio = (scene ? scene[dim ? 5 : 3] : .51) + bias;
        const cols = new Uint16Array(width);
        // Work right to left: if the next stroke covers the shadow, its
        // foreground bit is already known. Row zero is blank in the battle font.
        for (let x=width-1; x>=0; x--) {
            const left = Math.max(0,x-2), right = Math.min(w,x+3);
            let base = 0;
            for (let j=left; j<right; j++) base += means[j];
            base /= right-left;
            const cut = base + (hi-base)*cutRatio - .05*range;
            const overlap = base + (hi-base)*overlapRatio;
            for (let y=1; y<12; y++) {
                const i = y*w+x, level = gray[i], shadow = gray[i+w+1];
                if ((level>=cut && level-shadow>drop && shadow<lo+.63*range) ||
                    (level>=overlap && (cols[x+1] & (2<<y)))) cols[x] |= 1<<y;
            }
        }
        return cols;
    }
    const screen = {x:0,y:0,w:960,h:720};
    // Rank stripes across the entire screen. Most 12px glyphs have a blank first row.
    function stripes(bits) {
        const scores = [];
        for (let y=0; y<=180; y++) {
            let score=0;
            for (let x=0; x<256; x++) {
                const pos=y*256+x;
                let ink=0;
                for (let k=1;k<=11;k++) ink+=bits[pos+k*256];
                if (!ink || ink>10) continue;
                const edge=bits[pos]+(bits[pos-256]||0)+(bits[pos+3072]||0);
                score += (edge ? -1 : 1) * Math.min(ink,5);
            }
            if (score>18) scores.push({y,score});
        }
        const peaks=[];
        for (const p of scores.sort((a,b)=>b.score-a.score)) {
            if (!peaks.some(q=>Math.abs(p.y-q.y)<8)) peaks.push(p);
            if (peaks.length===6) break;
        }
        return peaks.sort((a,b)=>a.y-b.y);
    }
    function inkAt(cols,x) {
        let n=0;
        for (let k=0;k<12;k++) n+=pop(cols[x+k]);
        return n;
    }
    // Dark outlines of the 8x12 HP digits, padded to the same 2x2 feature
    // format as the message font. The bubble settles one DS pixel higher.
    const healDigits = new BattleSet({
        0:'132231312213312213132231000000000000',
        1:'210000222223322223000000000000000000',
        2:'230133232302221142323213000000000000',
        3:'330223233422221212322223000000000000',
        4:'002330231022200002222332000000000000',
        5:'123233301232241212333223000000000000',
        6:'012231130213312213333231000000000000',
        7:'310233223113201320332000000000000000',
        8:'222223221212221212322223000000000000',
        9:'132322312132312113132230000000000000'
    });
    function findHealDigits(light, w, h) {
        const cols = new Uint16Array(w), glyph = new Uint16Array(12);
        // The bubble is bright beside the middle six rows of each number.
        const margin = x => !((cols[x]|cols[x+1]|cols[x+2]|cols[x+3]) & 0x1f8);
        let best = null;
        for (let y=0; y<h; y++) {
            // Slide the 12-row dark outline down the sampled area.
            for (let x=0; x<w; x++) cols[x] = (cols[x]>>1) | ((1-light[y*w+x])<<11);
            if (y<11) continue;
            for (let x=4; x+12<=w; x++) {
                if (!(cols[x]|cols[x+1]) || !margin(x-4)) continue;
                // Check extra space for a lone digit; don't read 18 as 8.
                const single = x>=6 && x+14<=w && margin(x-6) && margin(x+8) && margin(x+10);
                if (!single && (x+20>w || !margin(x+16))) continue;
                let value = 0, score = 1;
                for (let left=x; left<x+(single ? 8 : 16); left+=8) {
                    glyph.set(cols.subarray(left,left+8));
                    const digit = healDigits.nearest(glyph,0,inkAt(glyph,0));
                    score = Math.min(score,digit.iou);
                    value = value*10 + digit.idx;
                }
                if (score >= .8 && (single || value >= 10) && (!best || score > best.score)) best = {value,score};
            }
        }
        return best;
    }
    function readHeal(pixels, channels, layout) {
        if (pixels.length !== healCrop.w*healCrop.h*channels) throw Error('回復量の入力サイズが不正です');
        let best = null;
        // Search around the message pitch, including sub-dot translations.
        for (const scale of [1,.95,1.05,.9,1.1,.85,1.15,.8,1.2,.75,1.25]) {
            const step = (layout?.step ?? pitch)*scale;
            const offsets = [0,step/3,2*step/3];
            for (const dx of offsets) for (const dy of offsets) {
                const w = Math.floor((healCrop.w-dx)/step), h = Math.floor((healCrop.h-dy)/step);
                const local = {step,dx:healCrop.x+dx,dy:healCrop.y+dy};
                const light = grid(pixels,channels,healCrop,0,0,w,h,{light:150,sat:1,layout:local});
                const hit = findHealDigits(light,w,h);
                if (hit && (!best || hit.score > best.score)) best = hit;
                if (best?.score >= .95) return best;
            }
        }
        return best;
    }
    // Locate the literal suffix first. Never parse a number out of unconstrained OCR text.
    function damageReader(dict) {
        const ids=s=>Array.from(s,c=>dict.idx.get(c));
        const digits=ids('０１２３４５６７８９'), suffix=ids('のダメージ'), total=ids('合計');
        if (![...digits,...suffix,...total].every(Number.isInteger)) return ()=>null;
        // Multi-hit results use 合計 for one recipient and 平均 for several.
        const prefixes=[total,ids('平均')].filter(pair=>pair.every(Number.isInteger));
        const offsets=[0,21,33,45,57];
        return ({cols,glyphs},contrast)=>{
            const anchors=new Map();
            for (const g of glyphs) {
                const j=suffix.indexOf(g.idx);
                if (j<0) continue;
                const x=g.x-offsets[j];
                anchors.set(x,(anchors.get(x)||0)+1);
            }
            const at=(x,i)=>dict.nearest(cols,x,inkAt(cols,x),[i])?.iou || 0;
            const grouped=left=>left>=24 && prefixes.find(([a,b])=>at(left-24,a)>.7 && at(left-12,b)>.7);
            for (const [x,votes] of anchors) {
                if (votes<3 || x<12 || x+69>cols.length) continue;
                const fit=suffix.map((i,j)=>at(x+offsets[j],i));
                if (fit.filter(v=>v>=.65).length<4 || fit.reduce((a,b)=>a+b,0)<3.6) continue;
                let value='', left=x, valid=true;
                while (left>=12 && value.length<4) {
                    if (grouped(left)) break;
                    const col=left-12, count=inkAt(cols,col);
                    if (count<3) break;
                    const first=dict.nearest(cols,col,count,digits);
                    const others=digits.filter(i=>i!==first.idx);
                    const other=dict.nearest(cols,col,count,others);
                    if (first.iou<.72) {valid=false; break;}
                    if (first.iou-other.iou<.075) {
                        // A harder mask can erase the upper-right stroke of 8.
                        // Also check a softer mask; never infer digits from message text.
                        const agrees = (cols, minIou, minLead) => {
                            const n=inkAt(cols,col);
                            const same=dict.nearest(cols,col,n,[first.idx]);
                            const rival=dict.nearest(cols,col,n,others);
                            return same.iou>=minIou && same.iou-rival.iou>=minLead;
                        };
                        if (!agrees(contrast(),.72,.075) && !(first.iou>=.84 && first.iou-other.iou>=.03 &&
                            agrees(contrast(true),.84,.03))) {valid=false; break;}
                    }
                    value = digits.indexOf(first.idx)+value;
                    left=col;
                }
                if (!valid || !value || /^0\d/.test(value)) continue;
                const prefix=grouped(left);
                if (!prefix && left>=12 && inkAt(cols,left-12)>2) continue;
                return {value:Number(value),sum:!!prefix,average:!!prefix && prefix!==total,left,x};
            }
            return null;
        };
    }
    // Maximize explained ink, not the number of characters. Unexplained regions may be skipped.
    function decode(dict, cols, opts) {
        const n = cols.length, sum = new Uint16Array(n+1);
        const score = new Float32Array(n+1), pick = [];
        for (let i=0; i<n; i++) sum[i+1] = sum[i]+pop(cols[i]);
        for (let x=n-12; x>=0; x--) {
            score[x] = score[x+1];
            const count = sum[x+12]-sum[x];
            if (count < 3 || count > 106 || pop(cols[x]) > 4) continue;
            const g = dict.nearest(cols, x, count, opts.allowed);
            if (!g || g.iou < (opts.confidence ?? 0.65) || (count < 8 && g.dist > 1)) continue;
            const s = count - 1.5*g.dist + score[x+12];
            if (s > score[x]) {pick[x] = g; score[x] = s;}
        }
        let text = '', last = 0, matched = 0;
        const glyphs = [];
        for (let x=0; x<=n-12; x++) {
            const g = pick[x];
            if (!g) continue;
            // A distant speck after a line of battle text is not punctuation.
            if (!opts.auto && x-last>9 && dict.ink[g.idx]<8) continue;
            if (sum[x]-sum[last] >= 8) text += '□';
            else if (x-last >= 5 && last) text += ' ';
            text += g.char;
            glyphs.push(g);
            matched += (sum[x+12]-sum[x]+dict.ink[g.idx]-g.dist)/2;
            last = x+12;
            x += 11;
        }
        // Don't accumulate unrelated background noise across the rest of the screen.
        const tail = opts.auto ? n : Math.min(n,last+12);
        if (sum[tail]-sum[last] >= 8 && text && !/[！？。]$/.test(text)) text += '□';
        return {text, glyphs, cols, coverage:matched/Math.max(1,sum[n])};
    }
    // Match the whole name against the original pixels, not a wildcard in the OCR text.
    // In particular, the small marks in パ and ン may disappear in compressed frames.
    function matchBossName(dict, row, name) {
        const first = row.glyphs[0];
        if (!first || first.char !== name[0] || row.text.startsWith(name)) return row;
        const end = first.x + 12 * name.length;
        if (end > row.cols.length) return row;
        const glyphs = [];
        let score = 0;
        for (let i = 0; i < name.length; i++) {
            const x = first.x + 12*i, idx = dict.idx.get(name[i]);
            if (idx == null) return row;
            const g = dict.nearest(row.cols, x, inkAt(row.cols,x), [idx]);
            if (!g || g.iou < .35) return row;
            score += g.iou;
            glyphs.push(g);
        }
        if (score / name.length < .83 || glyphs.filter(g=>g.iou >= .8).length < name.length-2) return row;
        const tail = decode(dict, row.cols.subarray(end), {});
        for (const g of tail.glyphs) g.x += end;
        return {...row, text:name + tail.text, glyphs:glyphs.concat(tail.glyphs)};
    }
    function recognizer(dict, options={}) {
        const opts = {...options};
        if (opts.charset) {
            opts.allowed = [...new Set(Array.from(opts.charset, c=>dict.idx.get(c)).filter(Number.isInteger))];
            if (!opts.allowed.length) throw Error('辞書に含まれる文字を指定してください');
        }
        const prev = [], damage = damageReader(dict);
        const contrastOpts={...opts,light:Math.min(255,(opts.light??180)+22)};
        const softOpts={...opts,light:Math.max(0,(opts.light??180)-16)};
        return (pixels, channels=4) => {
            const rect=opts.auto ? screen : crop;
            function line(cols,y) {
                if (!equal(prev[y]?.cols,cols)) {
                    const row=decode(dict,cols,opts);
                    prev[y]=opts.bossName ? matchBossName(dict,row,opts.bossName) : row;
                    prev[y].y=y;
                }
                const r=prev[y];
                const masks = [];
                function contrast(soft=false) {
                    const params = soft ? softOpts : contrastOpts;
                    return masks[+soft] ??= opts.auto
                        ? columns(grid(pixels,channels,rect,0,y,cols.length,12,params),cols.length,0)
                        : sample(pixels,channels,(y-154)/18,params);
                }
                return {...r,damage:damage(r,contrast)};
            }
            if (pixels.length !== rect.w*rect.h*channels) throw Error('入力サイズが不正です');
            if (!opts.auto) return [0,1].map(row=>line(sample(pixels,channels,row,opts),154+18*row));
            const bits=grid(pixels,channels,screen,0,0,256,192,opts);
            return stripes(bits).map(p=>line(columns(bits,256,p.y),p.y))
                .filter(r=>r.damage || (r.glyphs.length>=2 && r.coverage>=.48));
        };
    }
    function tracker() {
        let lastKey='', lastTime=-1, hits=0;
        return (rows,time)=>{
            const candidates=rows.filter(r=>r.damage);
            const hit=candidates.length===1 ? candidates[0] : null;
            const key=hit ? [hit.y,hit.damage.sum,hit.damage.average,hit.damage.value].join(':') : '';
            if (!key || key!==lastKey || time<lastTime || time-lastTime>.35) hits=0;
            if (key && (time!==lastTime || key!==lastKey)) hits++;
            lastTime=time;
            lastKey=key;
            return hits>=2 ? hit.damage : null;
        };
    }
    // All kana in the 12px battle font, including small and voiced forms.
    const commonBattle = {
 "ぁ": "000000002122013312002320002202000021",
 "ぃ": "000000002222000012000000001100000120",
 "ぅ": "000000000200020202011202001221000000",
 "ぇ": "000000000101020211011321001202000001",
 "ぉ": "000000002022013322002200001202001021",
 "あ": "010121021102133221023211022002011221",
 "い": "022220000002000022000000010000002220",
 "う": "001000102000202002112002012011000210",
 "え": "000001102011202110112121013002000002",
 "お": "010021020202133221022000012002011221",
 "か": "001001003221122001002002011221012000",
 "が": "001001003221122001002002122221111100",
 "き": "001000022122022202122202033211012110",
 "ぎ": "001000022122022202122202133211111110",
 "く": "000000001200002110020020110002000000",
 "ぐ": "000000001200002110020020112002002000",
 "け": "122221000000002000002002123221002000",
 "げ": "122221000000002000002002123221112000",
 "こ": "000011020012020002020002020002000001",
 "ご": "000011020012020002020002220002110001",
 "さ": "000000020121020202020202132202020200",
 "ざ": "010020020202020202130202132301120000",
 "し": "000000122220000002000002000002000120",
 "じ": "000000122220000002000002110002110120",
 "す": "010000020000022211022021132220020000",
 "ず": "010000021200022022133231220000110000",
 "せ": "001000123221002002002012123212002001",
 "ぜ": "001000123221002002002012123212112001",
 "そ": "001000203020222202222102202002002000",
 "ぞ": "001000203020223202222102122002021000",
 "た": "010002132220020011020202020202000102",
 "だ": "010002132220020011020202120202110102",
 "ち": "010000022300130202020202020202010020",
 "ぢ": "010000022300130202020202130202120020",
 "っ": "000000000200002001002002001102000120",
 "つ": "010000020000020002020002020020012210",
 "づ": "010000020000020002020002120020122210",
 "て": "010000020000021220031002030002020000",
 "で": "010000020000021220031002031102021100",
 "と": "000120111102012002011002020002000001",
 "ど": "000120111102012002011002130002110001",
 "な": "010020132200020021010202011322020010",
 "に": "000000122222000011020012020002020002",
 "ぬ": "000221023212020121132122020022002232",
 "ね": "010020132422011000020022020022012232",
 "の": "001220011002020220032001020002002220",
 "は": "122222000000020022020022132232020011",
 "ば": "122222000000020022020022132232130010",
 "ぱ": "122222000000020022020022032232120011",
 "ひ": "010220032002110002000002121221001000",
 "び": "010220032002110002000002122220112000",
 "ぴ": "010220032002110002000002022221122000",
 "ふ": "000011100210202002120202010021000221",
 "ぶ": "000011100210202002120202021021011221",
 "ぷ": "000011100210202002120202020021021221",
 "へ": "000020002200020000002100000110000011",
 "べ": "000020002200020000002100011110011011",
 "ぺ": "000020002200020000002100001110012011",
 "ほ": "122222000000202022202022223232202011",
 "ぼ": "122222000000202022202022223232112011",
 "ぽ": "122222000000202022202022123232120011",
 "ま": "001000022022022022133232022020012001",
 "み": "000021020202021321021200000212001220",
 "む": "010210022021132212020002100002020021",
 "め": "000221022212020121132101020002002221",
 "も": "001000022000133222022002012002000121",
 "ゃ": "000100002300002022013100002020001210",
 "や": "001000013100002122130010022120012210",
 "ゅ": "000000003310002011013232002020001210",
 "ゆ": "022220002100020022132231020020012210",
 "ょ": "000000000012000022013231002002000000",
 "よ": "000000000022000022122232020020020011",
 "ら": "002210020200202002202002021102000120",
 "り": "000000123200021001200002110011012210",
 "る": "000100201111203022222023101102000120",
 "れ": "010020132422011000020000022221000012",
 "ろ": "000100201101203002222002101102000120",
 "わ": "010020132422011000020000020002012221",
 "を": "010100022111132022022202021312012001",
 "ん": "000012002310120200000221000002000022",
 "ァ": "000000002000002012002110002110002100",
 "ィ": "000000000100000200000322002000000000",
 "ゥ": "000000001200002001013002002220000000",
 "ェ": "000000001002002002003222002002000001",
 "ォ": "000000001010002020002201013222001000",
 "ア": "010000020001020002021220020200032100",
 "イ": "000100000200002000003222020000100000",
 "ウ": "000000022100020001130002020011012210",
 "エ": "000001020002020002032222020002010002",
 "オ": "010010020020020200022002132222020000",
 "カ": "001001002002123220002001002002002221",
 "ガ": "001001002002123220002001112002112221",
 "キ": "000100020200130200022322020200010200",
 "ギ": "000100020200130200022322130200120200",
 "ク": "000100122001020002020002020120012100",
 "グ": "000100122001020002020002130120122100",
 "ケ": "000100122000020001020002022220020000",
 "ゲ": "000100122000020001020002132220130000",
 "コ": "010001020002020002020002020002022222",
 "ゴ": "010001020002020002020002120002132222",
 "サ": "001000123200002002002002123221002000",
 "ザ": "001000123200002002002002123221112000",
 "シ": "001000021101010002000002000020012200",
 "ジ": "001000021102010002000011110210112000",
 "ス": "000001020002020011020110032120000002",
 "ズ": "000001020002020011020110132120110002",
 "セ": "001000123221002002011102020202022101",
 "ゼ": "001000123221002002011102130202132101",
 "ソ": "010000012001000002000011000210022000",
 "ゾ": "010000012001000002000011110210112000",
 "タ": "000100002101130202020112020120012100",
 "ダ": "000100002101130202020112130120122100",
 "チ": "000100020201020202022321020200010200",
 "ヂ": "000100020201020202022321120200110200",
 "ッ": "001000000201002102000002001220000000",
 "ツ": "010000002001021002000002000020012200",
 "ヅ": "010000002001021002000002110020112200",
 "テ": "001000022000022002022221022000012000",
 "デ": "001000022000022002022221122000112000",
 "ト": "000000122222002000000200000200000010",
 "ド": "000000122222002000000200110200110010",
 "ナ": "001000002001002002123220002000002000",
 "ニ": "000001020002020002020002020002010002",
 "ヌ": "000001020002022002020220021210021011",
 "ネ": "000010020020020020130222021120011020",
 "ノ": "000001000002000011000110022100000000",
 "ハ": "000001000221022000000000022210000012",
 "バ": "000001000221022000000000132210110012",
 "パ": "000001000221022000000000032210120012",
 "ヒ": "000000123222002002002002011002010001",
 "ビ": "000000123222002002002002112002111001",
 "ピ": "000000123222002002002002012002120001",
 "フ": "010000020001020002020002020120022100",
 "ブ": "010000020001020002020011132210110000",
 "プ": "010000020002020002020011032210120000",
 "ヘ": "000110002100020000002000000200000020",
 "ベ": "000110002100020000002000020200020020",
 "ペ": "000110002100020000002000021200010020",
 "ホ": "010001020220020000132222020200020021",
 "ボ": "010001020220020000132222130200130021",
 "ポ": "010001020220020000132222030200130021",
 "マ": "010000020100020110020020020112032100",
 "ミ": "100010202020111111020202020202000001",
 "ム": "000001000122122102000011000220000022",
 "メ": "000001002002002011000210122120000001",
 "モ": "000100020200032321020202020202010201",
 "ャ": "000000002200000322001100002110001100",
 "ヤ": "001000123000002222002000020210022100",
 "ュ": "000001002002002002002022002202000001",
 "ユ": "000001020002020002020002032222000002",
 "ョ": "000000001001002202002202003322000000",
 "ヨ": "000000020102020202020202020202022221",
 "ラ": "001000202000202002202002202021002200",
 "リ": "000000122200000001000002000011122210",
 "ル": "000001122221000000122222000002000120",
 "レ": "000000122223000002000002000020000200",
 "ロ": "022222020002020002020002020002022222",
 "ワ": "022100020000020002020002020120022100",
 "ヲ": "010000020201020202020202020221022200",
 "ン": "010000020002011002000011000210002000",
 "ヴ": "012100020000130002020002130021122200",
 "ヶ": "000000000110002201000202000320000000",
 "ー": "000000001100000200000200000200000100",
 "・": "000000000000001100001100000000000000",
 "、": "000010000002000000000000000000000000",
 "。": "000011000022000011000000000000000000",
 "…": "001100001100001100001100001100001100",
 "？": "000000020000200000200212022000000000",
 "「": "000000000000000000122220200000100000",
 "」": "000000000002012223000000000000000000",
 "『": "000000000000000000222230222220120000",
 "』": "000000000023022222012222000000000000",
 "（": "000000000000000000000000022221100001",
 "）": "000000120012002210000000000000000000",
 "～": "000100002000002000000200000200000100",
 "♪": "000000000002000024142221013200000000",
 "★": "001000002312013441134430002433002100",
 "―": "000100000200000200000200000200000200",
 "将": "010011133332020100032211022201212322",
 "軍": "120001203212202222213333203322221002",
 "暗": "022221032322011000033233133222022122",
 "皇": "000101033322122222022233022222022312",
 "帝": "011100032221023200122322033201022221",
 "堕": "122201210122113122033233122222023312",
 "天": "100001202002202120223210202011201002",
 "使": "001000122222012201022212133322023302",
 "闇": "122222222100123333003322233222233223",
 "竜": "011000032330023220122333033222022223",
 "上": "000001000002122223002002002002001002",
 "空": "021001020222032022132133020222032112",
 "目": "000000223323202202202202202202122222",
 "文": "010001022002020211130120022102020002",
 "効": "011001131221032112020012132210022223",
 "果": "000101233211222210233322222220122202",
 "白": "012222020202130202020202020202012222",
 "光": "000101021202000320122200001323020213",
 "波": "101001011022033222022212133021031202",
 "向": "022222020000222230022020021221032223",
 "必": "000011001202102233020202022023001210",
 "殺": "011101022342111220121101221221012212",
 "技": "010101132322010001022112133021021202",
 "人": "000001000011001210122100000120000002",
 "像": "001000122222022111222222223333133121",
 "合": "001000012033022022112022022022002022",
 "平": "100100212200200200222322201200211200",
 "均": "001001123231002100131011020111022223",
 "呪": "022220032230122012202210202222122013",
 "士": "001000002002002002123223002002002001",
 "大": "010001020011021210132100020120020002",
 "女": "010001020202132112020020022212020002",
 "妖": "010000132221013102022021123220102002",
 "師": "022222122202122122203221223223202221",
 "幻": "001001012113111212111023200001222223",
 "弾": "102200222223012210032220033332133320",
 "怪": "012200122222111101211122212133110212",
 "教": "011110132221033332112111132221022202",
 "斬": "012211133333023321022222022000202222",
 "毒": "010110022332022222133332022223020333",
 "特": "021100132322021200022220133202022322",
 "番": "001100042333023222033333123322102222",
 "病": "001102032220021332123300022210022323",
 "盾": "000002232210222333233222222222221222",
 "石": "100010200322222202200202200202200222",
 "神": "010010120322032200022210133232033220",
 "突": "020101021202031220132310022211031202",
 "糸": "000101020311112300002222021200000212",
 "落": "010101022111130132023232132232021032",
 "虫": "012201020202020202132323020202022322",
 "計": "010000222223221223011000123222002000",
 "身": "000011033322222222022231022222022322",
 "閃": "122222222001232011122120222002233223",
 "風": "122222211201223323222313222221000012",
 "騎": "122212233311111222022232131212011321",
 "魔": "000002033321034332123331034323023223",
 "黒": "000011233221222222233331222221122022",
 "全": "001001012012022022112233022022002002",
 "前": "010000122332032333020220130002021222",
 "地": "001001123231023222002002123212022313",
 "足": "000001223121202011202232202022122012",
 "鉄": "010121113323021212021101132321020212",
 "球": "010101032331011001020121132222121121",
 "超": "011122133231022022101222220222222332",
 "高": "010222031200022232122222032222020323",
 "速": "101001011222023322113312021312022112",
 "連": "101001021232023322133333022222022222",
 "打": "010100132323020100020001032223020000",
 "！": "000000000000000000122212000000000000",
 "０": "000000022220200002200002122221000000",
 "１": "000000000000010000122221000000000000",
 "２": "000000020001200022200202122002000000",
 "３": "000000020020200002202002122221000000",
 "４": "000000000110001120011020132231000010",
 "５": "000000122110202002202002101221000000",
 "６": "000000022220202002202002111221000000",
 "７": "000000100000200000201221221000000000",
 "８": "000000021220202002202002122221000000",
 "９": "000000022010200202200202122321000000",
 "Ａ": "000000000121012120121020001220000011",
 "Ｂ": "000000122221202002202002122221000000",
 "Ｃ": "000000012210110011200002110011010010",
 "Ｄ": "000000122221200002200002110011012210",
 "Ｅ": "000000122221202002202002202002000000",
 "Ｆ": "000000122221200200200200200100000000",
 "Ｇ": "000000012210110011200002110211010210",
 "Ｈ": "000000122221002000002000123221000000",
 "Ｍ": "000000142221002210000221022000122221",
 "Ｐ": "000000122221200200200200122100000000"
};
    // Complete the Cureslime suffix alphabet only for Killer Armor. In other
    // battles even one missing dot can turn a １ into an Ｉ.
    const battle = {
        ...commonBattle,
        "Ｉ": "000000000000000000122221000000000000",
        "Ｊ": "000000000110000011000002122220000000",
        "Ｋ": "000000122221000200002200020020100001",
        "Ｌ": "000000122221000002000002000002000000",
        "Ｎ": "000000122221020000002100000110122221",
        "Ｏ": "000000012210110011200002110011012210",
        "Ｑ": "000000012210110011200002110021012211",
        "Ｒ": "000000122221200200200200122221000000",
        "Ｓ": "000000021020202002200202120221000000",
        "Ｔ": "000000200000200000222221200000100000",
        "Ｕ": "000000122210000011000002000011122210",
        "Ｖ": "000000121000001210000121012100110000",
        "Ｗ": "000000122200001221122200001221121000",
        "Ｘ": "000000110011011110002200020020100001",
        "Ｙ": "000000110000011000002221020000100000",
        "Ｚ": "000000100011200112202102220002000000"
    };

    // One registry per battle. A subset can watch later messages without blocking
    // the frame loop. A new action ends the previous action's wait.
    function createRegistry(onSubmit) {
        const rules = [];
        let pending = null;
        const register = rule => { rules.push(rule); };
        function finish(text) {
            const current = pending;
            pending = null;
            current?.resolve(text);
        }
        register.await = (...tests) => {
            finish(null);
            return new Promise(resolve => { pending = {tests, resolve}; });
        };
        function submit(id) {
            finish(null);
            onSubmit(id);
        }
        const contains = (part, id) => str => {
            if (str.includes(part)) submit(id);
        };
        function dispatch(str) {
            const current = pending;
            if (current && current.tests.some(test => test(str)) && pending === current) finish(str);
            for (const rule of rules) rule(str);
        }
        return {register, contains, submit, dispatch, cancel: () => finish(null)};
    }

    // Early branches consume argv in display order, not three lists. Keys are
    // from that branch's BattleEmulator.h; tokens follow ProcessInputBuilder.
    // A blank token is an observation inferred by the C++ parser (e.g. sleep).
    const number = n => String(n);
    const attack = n => `a${n}`;
    const multi = n => `m${n}`;
    // Use distinct argv prefixes even on a miss (0). The same spells have
    // different action IDs in Panderm and the other early battles.
    const crack = n => `k${n}`;
    const crackle = n => `l${n}`;
    const woosh = n => `v${n}`;
    const dragonSlash = n => `g${n}`;
    const miracleSlash = n => `q${n}`;
    const earlySkills = {54:miracleSlash, 56:'ac', 57:crackle, 58:woosh, 59:dragonSlash, 61:crack};
    // Bare h is a special medicine in these parsers, not a healing spell.
    const boosts = {26:'heal', 27:'def', 30:'b', 33:'u', 36:'midheal', 62:'at'};
    const heal = n => `h${n}`;
    const medicinalHerb = n => `herb${n}`;
    const earlyInputs = {
        gaikotu_new_arugo: {
            unread: {26:'h', 23:'herb'},
            1:number, 181:n=>`k${n}`, 25:attack, 26:heal, 23:medicinalHerb, 27:'def', 59:dragonSlash
        },
        reokonn_lv8_new_arugo: {
            // h0 marks enemy Heal. Keep the measured HP in history, but never
            // send a small enemy heal as a bare attack value to InputBuilder.
            ...earlySkills, 1:number, 25:attack, 26:n=>n === 0 ? 'h' : heal(n), 27:'b', 62:medicinalHerb,
            78:n=>`i${n}`, 79:n=>n < 28 ? 'h0' : number(n), 80:n=>`s${n}`
        },
        yo2_lv5_algorithm_v4: {
            // Bare h tells the emulator to skip only the amount check, not the action.
            unread: {26:'h'},
            1:number, 22:'y', 23:medicinalHerb, 24:'', 25:attack, 26:heal, 27:'def', 28:'r', 56:'ac', 59:dragonSlash, 61:crack,
            73:number, 74:'p', 75:number, 76:number, 77:number
        },
        bilyouma_new_arugo: {
            // Both sleep and waking occupy a hero slot, including a wake caused by a hit.
            1:number, 25:attack, 26:'heal', 27:'def', 35:'m', 40:'m', 50:'h', 54:miracleSlash, 55:'d', 56:'ac', 57:crackle,
            69:number, 70:'b', 71:'r', 72:'a', 73:dragonSlash, 75:crack, 85:woosh
        },
        zilyadama_new_arugo: {
            ...earlySkills, 1:number, 21:'', 25:attack, 26:'heal', 27:'def', 50:'h', 73:'m', 74:'b', 75:number, 76:number, 77:number
        },
        nusisama1_v2_new_arugo: {
            ...earlySkills, 1:number, 25:attack, 26:'heal', 27:'def', 50:'h', 71:n=>`t${n}`, 72:n=>`n${n}`
        },
        isinobanninn: {
            // Barrier and Kabuff have no damage marker in this matcher.
            ...boosts, 1:number, 25:attack, 34:multi, 39:'t', 49:'water', 50:'h', 83:'', 84:'', 85:number, 86:number
        },
        zuo_v2_new_arugo: {
            ...boosts, 1:number, 22:'y', 25:attack, 34:multi, 49:'water', 50:'h', 55:'d',
            83:'a', 84:number, 85:'r', 86:number
        },
        anonn_new_arugo: {
            ...boosts, 1:number, 21:'', 22:'y', 25:attack, 34:multi, 49:'water', 50:'h', 52:'gospel', 83:number, 84:'r', 85:number
        },
        silyarumana_new_arugo: {
            ...boosts, 1:number, 21:'', 22:'y', 25:attack, 34:multi, 49:'water', 50:'h', 52:'gospel',
            83:'m', 84:n=>`i ${n}`, 85:'t', 86:'d'
        },
        erusionn_new_arugo: {
            ...boosts, 1:number, 21:'', 25:attack, 34:multi, 39:'t', 50:'h', 80:number, 81:number, 82:number
        },
        gadonnko_new_arugo: {
            ...boosts, 1:number, 6:n=>`d${n}`, 17:'i', 21:'', 22:'y', 24:'', 25:attack, 28:'r',
            32:'m', 34:multi, 37:'f', 50:'h', 83:n=>`t${n}`, 84:n=>`n${n}`, 85:number
        },
        gureinaru_new_arugo: {
            ...boosts, 1:number, 25:attack, 34:multi, 39:'t', 50:'h', 82:number, 83:number, 85:number, 162:number
        },
        goreonn_new_arugo: {
            ...boosts, 1:number, 6:n=>`d${n}`, 21:'', 25:attack, 32:'m', 34:multi, 37:'f',
            39:'t', 44:n=>`swift${n}`, 49:'water', 50:'h', 86:n=>`t${n}`
        }
    };
    // Only chronological parsers need a token. Grouped input uses FLEE_ALLY (53) directly.
    for (const formats of Object.values(earlyInputs)) formats[53] = 'x';

    function buildEarlyInput(branch, history, h='?', m='?', s='?', actions) {
        const formats = earlyInputs[branch];
        if (!formats) return '';
        const tokens = [], sources = [];
        let pendingPuff = -1;
        for (const {actionId, damage} of history) {
            const id = actions?.[actionId]?.commandId ?? actionId;
            const format = formats[id];
            if (format == null || actions?.[actionId]?.historyOnly) break;
            // イシュダルの休みは y だけで表す。次の味方行動までに敵が先行しても p だけを消す。
            if (branch === 'yo2_lv5_algorithm_v4' && format === 'p') {
                pendingPuff = tokens.length;
            } else if (pendingPuff >= 0 && format && (actions?.[actionId]?.ally ?? getBoss({branch}).actions[id].ally)) {
                if (format === 'y') tokens.splice(pendingPuff, 1);
                pendingPuff = -1;
            }
            if (typeof format === 'function') {
                const token = Number.isInteger(damage) && damage >= 0 ? format(damage) : formats.unread?.[id];
                if (token == null) break;
                tokens.push(token);
                // Healing amounts and inferred status markers are not damage slots.
                if (actions?.[actionId]?.damage && actions[actionId].damage !== 'heal') sources.push(id);
            } else if (format) tokens.push(format);
        }
        if (!tokens.length) return '';
        const input = `${h} ${m} ${s} ${tokens.join(' ')}`;
        return sources.length ? `${input}-${sources.join(' ')}-` : input;
    }

    // Grouped input: enemy-ally-damages-sourceIDs-. Old three-list inputs remain valid.
    function buildGroupedInput(history, h='?', m='?', s='?', enemyActionsForTurn) {
        const enemy = [], ally = [], damages = [], sources = [];
        for (const {actionId, damage, target} of history) {
            const action = this.actions[actionId];
            // Never shift later damage values into an unread slot.
            if (!action || action.historyOnly || (action.damage && (!Number.isInteger(damage) || damage < 0))) break;
            const id = action.commandId ?? actionId;
            // Gernick PackHeroAction: bits 13..14 are the selected slot. An
            // unmarked spell would silently aim at the general while OCR waits.
            if (action.targetNames && !action.targetNames[target]) break;
            (action.ally ? ally : enemy).push(action.targetNames ? id | (target << 13) : id);
            if (action.damage || actionId === 1070) {
                damages.push(actionId === 1070 ? 0 : damage);
                // Grouping actions by side loses who dealt each chronological hit.
                sources.push(action.sourceId ?? id);
            }
        }
        if (!enemy.length && !ally.length) return '';
        if (enemyActionsForTurn?.(1) === 0) {
            s += ' pre';
            enemy.unshift(0);
        }
        const input = `${h} ${m} ${s} ${enemy.join(' ')}-${ally.join(' ')}-${damages.join(' ')}-`;
        return sources.length ? `${input}${sources.join(' ')}-` : input;
    }

    // Load boss scripts after vision_new.js and before vision.js. Example schema:
    // VisionNew.registerBoss(branch, {
    //     emulatorId, bossName,                // optional variant and OCR name hint
    //     turnActions: {enemyOdd, enemyEven, ally},
    //     actionFor(text) { ... },          // optional pure ID for two-frame agreement
    //     actions: {[id]: {names: {ja, en}, ally, damage}}, // false, true, 'total' or 'heal'
    //     setup({register, contains, submit, guard, getBattleState}) {
    //         register(contains(phrase, id));  // setup runs again on reset
    //         // getBattleState() returns {turn, slot, history}; guard() resolves a miss.
    //     },
    //     // Early branches use their own tokens above. For vision-native input:
    //     encode: VisionNew.buildGroupedInput  // or a custom encode(history,h,m,s)
    // });
    const bosses = new Map();
    function registerBoss(branch, definition) {
        if (!branch || typeof definition?.setup !== 'function' || !definition.actions) {
            throw Error('Expected branch, actions and setup');
        }
        const key = definition.emulatorId || '';
        if (!bosses.has(branch)) bosses.set(branch, new Map());
        const variants = bosses.get(branch);
        if (variants.has(key)) throw Error(`Duplicate OCR definition: ${branch}/${key}`);
        if (!definition.encode && Object.hasOwn(earlyInputs, branch)) {
            const actions = {};
            for (const [id, action] of Object.entries(definition.actions)) {
                const commandId = action.commandId ?? id;
                const formats = earlyInputs[branch];
                if (!Object.hasOwn(formats, commandId)) actions[id] = {...action, historyOnly:true};
                else if (formats.unread?.[commandId]) actions[id] = {...action, amountOptional:true};
                else actions[id] = action;
            }
            definition = {...definition, actions, encode(history,h,m,s) {
                return buildEarlyInput(branch,history,h,m,s,this.actions);
            }};
        }
        variants.set(key, definition);
    }
    function getBoss(emulator) {
        // Both rematch engines take the same grouped spells. Keep a single
        // scene candidate for automatic selection when neither is selected.
        const variants = bosses.get(emulator?.branch) ??
            (emulator?.branch === 'nusisama2_v2_new_arugo' ? bosses.get('nusisama2_new_arugo') : null);
        return variants?.get(emulator?.id) || variants?.get('') || null;
    }
    function emulatorForScene(scene, selected) {
        // Gyumei's floor changes the OCR thresholds only. Both fights use
        // the same rules and both WASM variants of gilyumei2_new_arugo.
        if (scene === battleThresholds.gilyumei1) scene = battleThresholds.gilyumei2;
        if (scene === battleThresholds.goreonn2) scene = battleThresholds.goreonn;
        // Keep the selected variant (e.g. shield/no shield) when it fits.
        if (sceneForBranch(selected?.branch) === scene && getBoss(selected)) return selected;
        // The rematch shares its OCR rules with the legacy engine, but Pages builds v2.
        if (scene === battleThresholds.nusisama2) return {branch:'nusisama2_v2_new_arugo'};
        // The two native skeleton profiles are not browser search targets.
        if (scene === battleThresholds.gaikotu) return {branch:'gaikotu_new_arugo'};
        const choices = [];
        for (const [branch, variants] of bosses) {
            const preset = sceneForBranch(branch);
            if (preset && preset !== scene) continue;
            const definition = variants.get('') || (variants.size === 1 && variants.values().next().value);
            if (!definition || (!preset && definition.bossName !== scene[0])) continue;
            choices.push({branch, id:definition.emulatorId});
        }
        return choices.length === 1 ? choices[0] : null;
    }

    // Keys are per-branch emulator IDs, not global OCR IDs. Keep the cue
    // separate from the label: こうげきりょく and spell results are not actions.
    // Compression can add a dakuten to き. Anchor at the end so the
    // こうげきりょく result after すてみ never becomes an attack.
    // てっこうまじんＡのこうげき can flicker to エうげき mid-message.
    const enemyHit = [1, '通常攻撃', /の(?:こ[う□][げけ□]|[□エ]う[げけ])[きぎ][！!□１]?$/, true];
    const allyHit = [25, '通常攻撃', /^あの(?:こ[う□][げけ□]|□う[げけ])[きぎ][！!□１]?$/, true];
    // The blank upper line can flicker to ―― or □―□ァ□ above あのこうげき！.
    // Keep the same action key through the flicker without stripping actor names.
    function stripAllyPrefixNoise(text) {
        return text.replace(/^[□ー―～…。ァ]+(?=あの)/, '');
    }
    const oldSkills = [[54,'ミラクルソード','ミラクルソード',true],
        [56,'アクロバットスター','アクロバットスターになった'],
        [57,'ヒャダルコ','ヒャダルコを',true], [58,'バギ','バギを',true],
        [59,'ドラゴン斬り','ドラゴン斬り',true], [61,'ヒャド','ヒャドを',true]];
    const failedFlee = 'まわりこまれてしまった';
    const defendCue = /^あは身をまもってい?る/;
    const defend = [27, 'ぼうぎょ', defendCue];
    const defendAction = {names:{ja:'ぼうぎょ（あ）', en:'Defend (ally)'}, ally:true, damage:false};
    const herb = [50, '特やくそう', '特やくそうを'];
    const buff = [30, 'スカラ', 'スカラをとなえ'];
    const psyche = [62, 'ためる', 'ちからをためた'];
    const enemyPsyche = [39, 'ためる', 'ちからをためた'];
    const doubleUp = [33, 'すてみ', 'すてみのかまえ'];
    // A single landed hit (including a finishing blow) omits 合計.
    const thrust = [34, 'さみだれづき', 'さみだれづき', 'total', {allowSingle:true}];
    // A missing が in the power-up result can be completed as the cast cue を.
    const healPowerUp = /(?:ベ?ホイミ|ベホイム).?パワーアップ/;
    const fullheal = [37, 'ベホマ', 'ベホマを'];
    const moreheal = [32, 'ベホイム', 'ベホイムを'];
    const mirror = [31, 'ミラーシールド', 'ミラーシールドを'];
    // Match the cast, not the recovery amount or a spell power-up. は keeps
    // ホイミ distinct from ベホイミ even in battles without Midheal.
    const heroHeal = [26,'ホイミ','はホイミを'];
    const heroMidheal = [36,'ベホイミ','ベホイミを'];
    const allyBoosts = [buff, psyche, herb, doubleUp, thrust, heroMidheal, heroHeal];
    const swift = [44,'しっぷうづき','しっぷうのごとく',true];
    const magicWater = [49,'まほうのせいすい','まほうのせいすいを'];
    const gospel = [52,'ゴスペルソング','ゴスペルソングを'];
    const inactive = [22,'行動不能',/まだたちあがれない|こしをぬかしている/];
    const middleAlly = [...allyBoosts, defend];
    const lateAlly = [...allyBoosts, fullheal, moreheal, mirror, swift, gospel, inactive];
    const bossAlly = [...lateAlly, defend, [47,'けんじゃのせいすい','けんじゃのせいすいを'],
        [48,'エルフののみぐすり','エルフののみぐすりを'], magicWater];
    const lateSoloAlly = [...bossAlly, [63,'バーハ',/(?<!フ)バーハを/],
        [38,'大ぼうぎょ',/こうげきにそなえ身がまえている|大ぼうぎょ/]];
    const laugh = [15, 'ふてきな笑い', 'ふてきにわらっている'];
    const disruptive = [16, 'いてつくはどう', 'いてつくはどう'];
    const kafrizz = [9, 'メラゾーマ', 'メラゾーマを', true];
    const darkBreath = [18, 'やみのほのお', 'やみのほのお', true];
    const skyAttack = [8, '上空から突撃', 'とつげきしてきた', true];
    // The idle enemy occupies a slot, but the legacy token stream has no marker for it.
    const mesmerized = [21,'みとれる',/はあに[み果見□]とれている/,false,{repeatAfterBlank:true}];
    const claws = [85, 'ツメできりさく', 'するどいツメ', true];
    const fireBreath = [83, 'かえんのいき', 'もえさかるかえん', true];
    const critical = [6, '痛恨の一撃', 'つうこんのいちげき', true, {replaces:1}];
    // シビれてうごけなくなった reports the hit, not a lost ally action.
    const paralysis = [[24,'マヒで動けない',/シビれてう[ごこ]けない/], [28,'マヒ回復','シビれがきえた']];

    function registerTextBattle(branch, turns, enemies, allies, grouped=false) {
        const bossName = sceneForBranch(branch)[0];
        const actions = {};
        const enemyRules = [enemyHit, ...enemies], allyRules = [allyHit, [53,'にげる',failedFlee], ...allies];
        for (const rules of [enemyRules, allyRules]) {
            const ally = rules === allyRules;
            for (const [id, label, , damage=false, options] of rules) {
                actions[id] = {names:{ja:`${label}（${ally ? 'あ' : bossName}）`}, ally, damage, ...options};
            }
        }
        if (branch === 'erugiosu_new_arugo') {
            // The same wake-up line can also be a hit cancelling a sleeping turn.
            actions[46] = {names:{ja:'ターンスキップ（あ）'}, ally:true, damage:false};
        }
        registerBoss(branch, {
            bossName, actions,
            phrases: [...enemyRules, ...allyRules].map(rule => rule[2]).filter(cue => typeof cue === 'string'),
            turnActions:{enemyOdd:turns[0], enemyEven:turns[1] ?? turns[0], ally:1},
            actionFor(text) {
                if (healPowerUp.test(text)) return null;
                if (branch === 'gerunikku1_new_arugo') {
                    if (text.includes('どうすればよいのかわからない')) return 189;
                    // Both OCR readings must share one key while the message is on screen.
                    if (/からだが[つづ]いてゆかず/.test(text)) return 191;
                }
                // A transient dakuten during one claw animation must keep the same action key.
                text = stripAllyPrefixNoise(text).replace('するどいヅメ', 'するどいツメ');
                const rules = /^あ[はの]/.test(text) || text.includes(failedFlee) ? allyRules : enemyRules;
                for (const [id, , cue] of rules) {
                    if (typeof cue === 'string' ? text.includes(cue) : cue.test(text)) return id;
                }
                return null;
            },
            setup({register, submit, guard, getBattleState, finishBattle}) {
                if (branch === 'erugiosu_new_arugo') {
                    erugiosu(this, {register, submit, getBattleState, finishBattle});
                    return;
                }
                if (branch === 'gerunikku1_new_arugo') {
                    const gone = new Map();
                    let confused = false;
                    register(text => {
                        // The general can fall before either escort. Zaki and
                        // Zaraki announce a kill differently from physical hits.
                        const kill = /^(ゲルニック将軍|てっこうまじん[ＡＢAB])(?:をたおした|のいきのねをとめた)/.exec(text);
                        if (kill) {
                            const name = kill[1].normalize('NFKC');
                            if (!gone.has(name)) {
                                // The result can arrive after the UI has advanced to the next turn.
                                const history = getBattleState?.().history ?? [];
                                const turn = history.at(-1)?.turn ?? 1;
                                const acted = history.filter(e => e.turn === turn && !actions[e.actionId].ally &&
                                    e.detail?.normalize('NFKC').startsWith(name)).length;
                                gone.set(name, {turn, acted, slots:name === bossName ? 2 : 1});
                            }
                        }
                        // An instant kill has no damage line, even when an escort covers.
                        if (kill && text.includes('のいきのねをとめた') && getBattleState?.().history.at(-1)?.actionId === 70) guard();
                        if (gone.size === 3) finishBattle();
                        if (text.includes('あはこんらんしている')) confused = true;
                        const id = this.actionFor(text);
                        if (id == null) return;
                        submit(confused && id === 53 ? 192 : id);
                        confused = false;
                    });
                    return {
                        enemyActionsForTurn(turn) {
                            let count = turns[0];
                            for (const dead of gone.values()) {
                                if (turn === dead.turn) count -= dead.slots - dead.acted;
                                else if (turn > dead.turn) count -= dead.slots;
                            }
                            return count;
                        }
                    };
                }
                register(text => {
                    // A cast interrupted by マホトラ has no numeric damage line.
                    if (branch === 'zilyadama_new_arugo' && /しかし[ＭM][ＰP]がたりない/.test(text)) {
                        const pending = getBattleState?.().history.at(-1);
                        if (pending?.damage < 0 && [57,58,61].includes(pending.actionId)) guard();
                        return;
                    }
                    const id = this.actionFor(text);
                    if (branch === 'silyarumana_new_arugo' && id === 22) {
                        // A gust against an already fallen hero repeats the skip text.
                        // The hero cannot act between the boss's two actions.
                        const state = getBattleState?.();
                        if (state?.slot === 2 && state.history.at(-1)?.actionId === 85) return;
                    }
                    if (id != null) submit(id);
                });
            },
            encode: grouped ? buildGroupedInput : undefined
        });
    }

    // Slime.dst: targets 1..3 are A, Cruelcumber, B. The guest acts on AI;
    // his hits belong in the damage stream but never in the hero command list.
    const slimeEnemies = ['スライムＡ', 'ズッキーニャ', 'スライムＢ'];
    registerBoss('slime_new_arugo', {
        bossName: battleThresholds.slime[0],
        phrases: [...slimeEnemies, 'イザヤール', 'をたおした', 'はにげだした'],
        turnActions: {enemyOdd:3, enemyEven:2, ally:2},
        actions: {
            1: {names:{ja:'攻撃（スライムＡ）'}, ally:false, damage:true},
            1001: {names:{ja:'攻撃（ズッキーニャ）'}, ally:false, damage:true, commandId:1},
            1002: {names:{ja:'攻撃（スライムＢ）'}, ally:false, damage:true, commandId:1},
            195: {names:{ja:'にげる（敵）'}, ally:false, damage:false},
            25: {names:{ja:'攻撃（あ）'}, ally:true, damage:true},
            27: defendAction,
            53: {names:{ja:'にげる（あ）'}, ally:true, damage:false},
            1003: {names:{ja:'攻撃（イザヤール）'}, ally:true, damage:true, guest:true},
            26: {names:{ja:'ホイミ（イザヤール）'}, ally:true, damage:false, guest:true}
        },
        actionFor(text) {
            if (allyHit[2].test(text)) return 25;
            if (defendCue.test(text)) return 27;
            if (text.includes(failedFlee)) return 53;
            if (text.startsWith('イザヤールはホイミを')) return 26;
            if (text.startsWith('イザヤールの') && enemyHit[2].test(text)) return 1003;
            const i = slimeEnemies.findIndex(name => text.startsWith(name));
            if (i < 0) return null;
            if (text.includes('はにげだした')) return 195;
            return enemyHit[2].test(text) ? [1,1001,1002][i] : null;
        },
        setup({register, submit, finishBattle}) {
            const gone = new Set();
            register(text => {
                const id = this.actionFor(text);
                if (id != null) submit(id);
                const enemy = slimeEnemies.find(name => text.startsWith(name+'をたおした') || text.startsWith(name+'はにげだした'));
                if (enemy) gone.add(enemy);
                if (gone.size === slimeEnemies.length) finishBattle();
            });
        },
        targetFor(text) {
            return slimeEnemies.findIndex(name => text.startsWith(name+'に')) + 1;
        },
        encode(history, h='?', m='?', s='?') {
            const enemies = [], hero = [], damages = [], sources = [];
            for (const {actionId, damage, target} of history) {
                const action = this.actions[actionId];
                if (!action || (action.damage && (!Number.isInteger(damage) || damage < 0))) break;
                if (!action.ally) enemies.push(action.commandId ?? actionId);
                else if (!action.guest) hero.push(actionId === 25 && target ? `25:${target}` : actionId);
                if (action.damage) {
                    damages.push(damage);
                    sources.push(actionId); // Preserve the guest and individual enemy slots.
                }
            }
            if (!hero.length || (!enemies.length && !damages.length)) return '';
            const input = `${h} ${m} ${s} ${enemies.join(' ')}-${hero.join(' ')}-${damages.join(' ')}`;
            return sources.length ? `${input}-${sources.join(' ')}-` : input;
        }
    });

    // The event starts with one enemy. Called Cureslimes keep their letters,
    // but the emulator reuses the first vacant slot, not the next letter.
    const armorTargets = [null, 'キラーアーマー', ...Array.from({length:7}, (_,i)=>`増援${i+1}`)];
    const armorCues = [
        ['ラリホーマを',196], ['なかまをよんだ',197], ['やいばくだき',198], ['ベホマを',199],
        ['さみだれづき',34], ['しっぷうのごとく',44], ['ねらいすました突き',45], ['ちからをためた',62],
        ['けものづき',69], ['きゅうしょづき',70], ['ザキを',71], ['ザラキを',72],
        ['スカラをとなえ',30], ['ミラーシールドを',31], ['ベホイムを',32], ['すてみのかまえ',33],
        ['ベホイミを',36], ['ホイミを',26], ['特やくそうを',50], ['ゴスペルソングを',52],
        ['こうげきにそなえ身がまえている',38], ['大ぼうぎょ',38], ['一閃づき',45], ['いっせんづき',45],
        ['まだたちあがれない',22], ['こしをぬかしている',22], ['あはねむっている',35], [failedFlee,53]
    ];
    registerBoss('kira_ama_new_arugo', {
        bossName: battleThresholds.killerArmor[0], groupBattle:true,
        phrases: [...armorCues.map(([cue])=>cue), 'ベホマスライム', 'みとれている', 'にはきかなかった',
            'のいきのねをとめた', 'ダメージをあたえられない', 'をたおした'],
        turnActions: {enemyOdd:1, enemyEven:1, ally:1},
        actions: {
            1:   {names:{ja:'攻撃（敵）'}, ally:false, damage:true},
            21:  {names:{ja:'みとれる'}, ally:false, damage:false},
            196: {names:{ja:'ラリホーマ'}, ally:false, damage:false},
            197: {names:{ja:'ベホマスライム呼び'}, ally:false, damage:false},
            198: {names:{ja:'やいばくだき'}, ally:false, damage:true},
            199: {names:{ja:'ベホマ'}, ally:false, damage:false},
            22:  {names:{ja:'行動不能（あ）'}, ally:true, damage:false, historyOnly:true},
            26:  {names:{ja:'ホイミ（あ）'}, ally:true, damage:false},
            30:  {names:{ja:'スカラ（あ）'}, ally:true, damage:false},
            31:  {names:{ja:'ミラーシールド（あ）'}, ally:true, damage:false},
            32:  {names:{ja:'ベホイム（あ）'}, ally:true, damage:false},
            33:  {names:{ja:'すてみ（あ）'}, ally:true, damage:false},
            35:  {names:{ja:'ねむっている（あ）', en:'Asleep'}, ally:true, damage:false},
            36:  {names:{ja:'ベホイミ（あ）'}, ally:true, damage:false},
            37:  {names:{ja:'ベホマ（あ）'}, ally:true, damage:false},
            38:  {names:{ja:'大ぼうぎょ（あ）'}, ally:true, damage:false},
            50:  {names:{ja:'特やくそう（あ）'}, ally:true, damage:false},
            52:  {names:{ja:'ゴスペルソング（あ）'}, ally:true, damage:false},
            53:  {names:{ja:'にげる（あ）'}, ally:true, damage:false},
            25:  {names:{ja:'攻撃（あ）'}, ally:true, damage:true, targetNames:armorTargets},
            27:  defendAction,
            34:  {names:{ja:'さみだれづき（合計）'}, ally:true, damage:'total', allowSingle:true, averageId:1035},
            1035:{names:{ja:'さみだれづき（平均）'}, ally:true, damage:'total', commandId:34},
            44:  {names:{ja:'しっぷうづき'}, ally:true, damage:true, targetNames:armorTargets},
            45:  {names:{ja:'一閃づき'}, ally:true, damage:true, targetNames:armorTargets},
            62:  {names:{ja:'ためる'}, ally:true, damage:false},
            69:  {names:{ja:'けものづき'}, ally:true, damage:true, targetNames:armorTargets},
            70:  {names:{ja:'きゅうしょづき'}, ally:true, damage:true, targetNames:armorTargets},
            1070:{names:{ja:'きゅうしょづき（即死）'}, ally:true, damage:false, targetNames:armorTargets, commandId:70, replaces:70},
            71:  {names:{ja:'ザキ'}, ally:true, damage:false, targetNames:armorTargets},
            72:  {names:{ja:'ザラキ'}, ally:true, damage:false, targetNames:armorTargets}
        },
        actionFor(text) {
            // A hole between the two rows can be completed as a second の.
            text = text.replace(/^[□ー―…。]+(?=あ[はの])/, '').replace(/^あの[の□](?=こうげき)/,'あの');
            if (allyHit[2].test(text)) return 25;
            if (defendCue.test(text)) return 27;
            if (!text.startsWith('あ') && enemyHit[2].test(text)) return 1;
            if (/はあに[み果見□]とれて(?:いる|こんらんした|シビれた)/.test(text)) return 21;
            if (healPowerUp.test(text)) return null;
            if (/^あ[はの]/.test(text) && text.includes('ベホマを')) return 37;
            return armorCues.find(([cue])=>text.includes(cue))?.[1] ?? null;
        },
        setup({register, submit, guard, getBattleState, finishBattle}) {
            const slots = new Map([['キラーアーマー',1]]);
            const nameOf = name => name === 'ベホマスライム' ? name+'Ａ' : name;
            // Initiative is fixed before a summon. Results can arrive after the
            // last action already advanced the UI to the next turn.
            let rosterTurn = 0, participants = new Set();
            register(text => {
                const joined = /^(ベホマスライム[Ａ-Ｚ]?)があらわれた/.exec(text);
                const kill = /^(キラーアーマー|ベホマスライム[Ａ-Ｚ]?)(をたおした|のいきのねをとめた)/.exec(text);
                if (joined || kill) {
                    const history = getBattleState?.().history ?? [];
                    const last = history.at(-1);
                    const turn = last?.turn ?? 0;
                    if (turn !== rosterTurn) {
                        rosterTurn = turn;
                        participants = new Set(slots.keys());
                    }
                    const name = nameOf((joined || kill)[1]);
                    if (kill) {
                        if (kill[2] === 'のいきのねをとめた' && last?.actionId === 70 && last.damage < 0) submit(1070);
                        // A slain enemy loses only an action it hasn't taken yet.
                        const acted = history.some(entry => entry.turn === turn && !this.actions[entry.actionId].ally &&
                            nameOf(/^(キラーアーマー|ベホマスライム[Ａ-Ｚ]?)/.exec(entry.detail)?.[1]) === name);
                        if (!acted) participants.delete(name);
                        slots.delete(name);
                        if (!slots.size) finishBattle();
                        return;
                    }
                    if (slots.has(name)) return;
                    const used = new Set(slots.values());
                    let slot = 2;
                    while (used.has(slot)) slot++;
                    slots.set(name,slot);
                    return;
                }
                if (/ミス！.*ダメージをあたえられない/.test(text)) return guard();
                const id = this.actionFor(text);
                if (id != null) submit(id);
            });
            return {
                enemyActionsForTurn(turn) {
                    return turn === rosterTurn ? participants.size : slots.size;
                },
                targetFor(text) {
                    const result = /^(?:ミス！)?(キラーアーマー|ベホマスライム[Ａ-Ｚ]?)(?:に|のいきのね|は.*(?:ひらりと|はじきかえした))/.exec(text);
                    return result && slots.get(nameOf(result[1]));
                }
            };
        },
        encode(history, h='?', m='?', s='?') {
            const enemies = [], hero = [], damages = [], sources = [];
            for (const {actionId, damage, target} of history) {
                const action = this.actions[actionId];
                if (!action || action.historyOnly || (action.targetNames && !action.targetNames[target]) ||
                    (action.damage && (!Number.isInteger(damage) || damage < 0))) break;
                // Forced sleep consumes a history slot but the matcher inserts it automatically.
                if (actionId === 35) continue;
                const id = action.commandId ?? actionId;
                if (!action.ally) enemies.push(id);
                else hero.push(target > 1 ? `${id}:${target}` : id);
                // The message reports a total or per-recipient average, not
                // individual thrusts. Instant death hides the damage entirely.
                if (action.damage || actionId === 1070) {
                    damages.push(actionId === 1070 ? 0 : damage);
                    sources.push(actionId === 34 ? 1034 : actionId);
                }
            }
            if (!hero.length || (!enemies.length && !damages.length)) return '';
            const input = `${h} ${m} ${s} ${enemies.join(' ')}-${hero.join(' ')}-${damages.join(' ')}`;
            return sources.length ? `${input}-${sources.join(' ')}-` : input;
        }
    });

    // Native profiles. Never send the A/B IDs to the single-enemy WASM.
    for (const [branch,count] of [['gaikotu_solo',1],['gaikotu_pair',2]]) {
        registerTextBattle(branch, [count], [
            [181,'かぶと割り',/かぶと[割わ連]り/,true]
        ], [[59,'ドラゴン斬り','ドラゴン斬り',true], defend,
            [26,'ホイミ','はホイミを','heal'], [23,'やくそう','はやくそうを','heal']], true);
    }
    const soloSkeleton = getBoss({branch:'gaikotu_solo'});
    const skeletonActor = text => /がいこつ([ＡＢAB])/.exec(text)?.[1].normalize('NFKC');
    function encodePair(history, h='?', m='?', s='?', countFor) {
        const turns = [];
        let row = [], hero = 0;
        for (const {actionId, damage, detail} of history) {
            const action = this.actions[actionId];
            if (!action || actionId === 53) break;
            const read = Number.isInteger(damage) && damage >= 0;
            if (action.damage && !read && !action.amountOptional) break;
            if (action.ally) ++hero;
            const id = !action.ally && detail && !skeletonActor(detail) ? 2000 + actionId % 1000 : actionId;
            row.push(`${id} ${action.damage ? (read ? damage : '?') : 0}`);
            if (row.length !== countFor(turns.length+1)+1) continue;
            if (hero !== 1) break;
            turns.push(row.join(' '));
            row = [];
            hero = 0;
        }
        if (!turns.length) return '';
        return `${h} ${m} ${s} pair ${countFor(1) === 0 ? 'pre ' : ''}${turns.join('/')}`;
    }
    registerBoss('gaikotu_new_arugo', {
        ...soloSkeleton, groupBattle:true,
        actions:{...soloSkeleton.actions,
            1001:{...soloSkeleton.actions[1], names:{ja:'通常攻撃（がいこつＢ）'}},
            1181:{...soloSkeleton.actions[181], names:{ja:'かぶと割り（がいこつＢ）'}},
            23:{...soloSkeleton.actions[23], amountOptional:true},
            26:{...soloSkeleton.actions[26], amountOptional:true}},
        phrases:[...soloSkeleton.phrases, 'がいこつＡ', 'がいこつＢ', 'かぶと割り', 'をたおした',
            'しかしがいこつたちは', 'まだこちらにきづいていない'],
        actionFor(text) {
            const id = soloSkeleton.actionFor(text.replace(/』$/, '！'));
            if (id !== 1 && id !== 181) return id;
            // A broken name on a B frame must not turn it into a new A attack.
            if (!/がいこつ(?:[ＡＢAB]|[のは])/.test(text)) return null;
            return skeletonActor(text) === 'B' ? id+1000 : id;
        },
        setup({register, submit, getBattleState, finishBattle}) {
            let preemptive = false, pair = false, formationBranch;
            let killedTurn = Infinity, killedActor, acted = false;
            const confirm = () => { formationBranch = pair ? 'gaikotu_pair_new_arugo' : 'gaikotu_new_arugo'; };
            register(text => {
                const opening = /しかしがいこつ(たち)?は□?まだこちらにきづいていない/.exec(text);
                if (opening) {
                    preemptive = true;
                    pair = Boolean(opening[1]);
                    confirm();
                    return;
                }
                const history = getBattleState?.().history ?? [];
                const kill = /^がいこつ([ＡＢAB])?をたおした/.exec(text);
                if (kill) {
                    const actor = skeletonActor(text);
                    if (!actor || !pair) return finishBattle();
                    if (killedActor === actor) return;
                    if (killedActor) return finishBattle();
                    killedActor = actor;
                    killedTurn = history.at(-1)?.turn ?? 1;
                    acted = history.some(e => e.turn === killedTurn && !this.actions[e.actionId].ally &&
                        skeletonActor(e.detail) === actor);
                    return;
                }
                // Reserve the third slot on roster evidence, but don't select the
                // pair build until all three actions belong to this opening turn.
                if (!formationBranch && skeletonActor(text)) pair = true;
                const id = this.actionFor(text);
                if (id == null) return;
                if (!formationBranch) {
                    if (!this.actions[id].ally && history.some(e => !this.actions[e.actionId].ally)) pair = true;
                    if (history.length+1 === (pair ? 3 : 2)) confirm();
                }
                submit(id);
            });
            return {
                get formationBranch() { return formationBranch; },
                enemyActionsForTurn(turn) {
                    if (turn === 1 && preemptive) return 0;
                    return pair && (turn < killedTurn || (turn === killedTurn && acted)) ? 2 : 1;
                }
            };
        },
        encode(history, h, m, s='?', enemyActionsForTurn, formationBranch) {
            const preemptive = enemyActionsForTurn?.(1) === 0;
            if (formationBranch === 'gaikotu_pair_new_arugo' || enemyActionsForTurn?.(preemptive ? 2 : 1) === 2) {
                return encodePair.call(this, history, h, m, s, enemyActionsForTurn);
            }
            let end = 0;
            for (const [i, entry] of history.entries()) {
                const action = this.actions[entry.actionId];
                if (!action || (action.damage && !(entry.damage >= 0) && !action.amountOptional)) break;
                if (i === 0 && preemptive) {
                    if (!action.ally) break;
                } else {
                    if ((i - Number(preemptive)) % 2 === 0) {
                        // After the opener the API can narrow on an enemy hit alone.
                        if (i && !action.ally) end = i + 1;
                        continue;
                    }
                    if (action.ally === this.actions[history[i-1].actionId].ally) break;
                }
                end = i + 1;
            }
            if (!end) return '';
            return buildEarlyInput('gaikotu_new_arugo', history.slice(0,end), h, m,
                preemptive ? `${s} pre` : s, this.actions);
        }
    });
    // Share the reader across a formation switch; keep the native debug profiles separate.
    registerBoss('gaikotu_pair_new_arugo', getBoss({branch:'gaikotu_new_arugo'}));
    const skeletons = getBoss({branch:'gaikotu_pair'});
    skeletons.groupBattle = true;
    skeletons.phrases.push('がいこつＡ','がいこつＢ','かぶと割り');
    for (const id of [1,181]) {
        const action = skeletons.actions[id];
        const label = action.names.ja;
        action.names = {ja:label.replace('がいこつ','がいこつＡ')};
        skeletons.actions[id+1000] = {...action, names:{ja:label.replace('がいこつ','がいこつＢ')}};
    }
    const skeletonAction = skeletons.actionFor;
    skeletons.actionFor = function(text) {
        // A flickering ！→』 must not split one attack into two OCR slots.
        const id = skeletonAction.call(this, text.replace(/』$/, '！'));
        if (id !== 1 && id !== 181) return id;
        const actor = /がいこつ([ＡＢAB])/.exec(text)?.[1];
        if (!actor) return null;
        return /[ＢB]/.test(actor) ? id+1000 : id;
    };

    const metaruCues = [
        ['メタルスライムはメラを',197], ['メタルスライムはにげだした',195],
        ['あはメタル斬り',196], ['あはドラゴン斬り',59], ['あはホイミを',26],
        ['あはヒャドを',61], ['あはバギを',58], ['あはやくそうを',23],
        ['あは上やくそうを',198], ['あは特やくそうを',50]
    ];
    registerBoss('metaru_new_arugo', {
        bossName: battleThresholds.metaru[0],
        phrases: [...metaruCues.map(([cue]) => cue), 'みとれて', 'ダメージをあたえられない'],
        turnActions: {enemyOdd:1, enemyEven:1, ally:1},
        actions: {
            1:   {names:{ja:'攻撃（メタルスライム）'}, ally:false, damage:true},
            197: {names:{ja:'メラ'}, ally:false, damage:true},
            195: {names:{ja:'にげる（メタルスライム）'}, ally:false, damage:false},
            21:  {names:{ja:'みとれる'}, ally:false, damage:false},
            25:  {names:{ja:'攻撃（あ）'}, ally:true, damage:true},
            196: {names:{ja:'メタル斬り'}, ally:true, damage:true},
            59:  {names:{ja:'ドラゴン斬り'}, ally:true, damage:true},
            27:  defendAction,
            53:  {names:{ja:'にげる（あ）'}, ally:true, damage:false},
            26:  {names:{ja:'ホイミ'}, ally:true, damage:false},
            61:  {names:{ja:'ヒャド'}, ally:true, damage:false},
            58:  {names:{ja:'バギ'}, ally:true, damage:false},
            23:  {names:{ja:'やくそう'}, ally:true, damage:false},
            198: {names:{ja:'上やくそう'}, ally:true, damage:false},
            50:  {names:{ja:'特やくそう'}, ally:true, damage:false}
        },
        actionFor(text) {
            if (allyHit[2].test(text)) return 25;
            if (defendCue.test(text)) return 27;
            if (text.includes(failedFlee)) return 53;
            if (text.startsWith('メタルスライムの') && enemyHit[2].test(text)) return 1;
            if (text.startsWith('メタルスライムは') && (text.includes('みとれて') || mesmerized[2].test(text))) return 21;
            return metaruCues.find(([cue]) => text.startsWith(cue))?.[1] ?? null;
        },
        setup({register, submit, guard, finishBattle}) {
            register(text => {
                if (text.includes('ミス！メタルスライムにダメージをあたえられない')) return guard();
                const id = this.actionFor(text);
                if (id != null) submit(id);
                if (id === 195) finishBattle();
            });
        },
        encode(history, h, m, s) {
            // WebApi requires a hero command for every enemy action. Keep an
            // enemy-first escape in history without inventing the unplayed move.
            let end = 0;
            for (const [i, {actionId, damage}] of history.entries()) {
                const action = this.actions[actionId];
                if (!action || (action.damage && (!Number.isInteger(damage) || damage < 0))) break;
                if (i % 2 && action.ally === this.actions[history[i-1].actionId].ally) break;
                if (i % 2 || action.ally) end = i+1;
            }
            return buildGroupedInput.call(this, history.slice(0,end), h, m, s);
        }
    });

    registerTextBattle('hagure_new_arugo', [1], [
        [21,'みとれる',/はぐれメタルは(?:あに)?[み果見□]とれて/,false,{repeatAfterBlank:true}],
        [201,'イオ','イオを',true], [195,'にげる','はぐれメタルはにげだした']
    ], [heroHeal, defend, buff, moreheal, thrust, heroMidheal, fullheal, swift, herb,
        [45,'一閃づき',/一閃づき|いっせんづき|ねらいすました突き/,true], [63,'バーハ','バーハを'],
        [69,'けものづき','けものづき',true], [70,'きゅうしょづき','きゅうしょづき',true],
        [71,'ザキ','ザキを'], [72,'ザラキ','ザラキを']
    ], true);
    const hagure = getBoss({branch:'hagure_new_arugo'});
    hagure.actions[34].sourceId = 1034;
    hagure.actions[1070] = {names:{ja:'きゅうしょづき（即死）'}, ally:true, damage:false,
        commandId:70, sourceId:1070, replaces:70};
    hagure.phrases.push('おどろきとまどっている', 'まだこちらにきづいていない', 'ねらいすました突き',
        'ダメージをあたえられない', 'みとれている', 'をたおした', 'のいきのねをとめた');
    hagure.setup = function({register, submit, finishBattle, getBattleState}) {
        let preemptive = false;
        register(text => {
            if (/はぐれメタルは□?(?:おどろきとまどっている|まだこちらにきづいていない)/.test(text)) {
                preemptive = true;
                return;
            }
            if (text === 'あはしんでしまった！') return finishBattle();
            if (text.includes('はぐれメタルのいきのねをとめた')) {
                const last = getBattleState?.().history.at(-1);
                if (last?.actionId === 70 && last.damage < 0) submit(1070);
                return finishBattle();
            }
            const id = this.actionFor(text);
            if (id == null || (!this.actions[id].ally && !/はぐれメタル[はの]/.test(text))) return;
            submit(id);
            if (id === 195) finishBattle();
        });
        return {enemyActionsForTurn:turn => turn === 1 && preemptive ? 0 : 1};
    };
    hagure.encode = function(history, h, m, s='?', enemyActionsForTurn, _formationBranch, status) {
        if (status?.lv != null) s += ` hp=${status.hp} mp=${status.mp} lv=${status.lv}`;
        return buildGroupedInput.call(this, history, h, m, s, enemyActionsForTurn);
    };

    registerTextBattle('reokonn_lv8_new_arugo', [1], [
        [78,'いなずまづき',/いな[ずす]ま[づつ]き/,true], [79,'ホイミ','はホイミを','heal'],
        [80,'さみだれづき',/さみだれ[づつ]き/,'total',{allowSingle:true}]
    ], [...oldSkills, [26,'ホイミ','はホイミを','heal'], defend, [62,'やくそう','はやくそうを','heal'],
        [49,'まほうのせいすい','まほうのせいすいを'], [151,'せいすい','せいすいを',true]]);
    registerTextBattle('yo2_lv5_algorithm_v4', [1], [
        // Only the announcement is an action, not the following ぱふぱふぱふぱふ….
        [73,'タナトスハント','タナトスハント',true], [74,'ぱふぱふ',/[ぱばは]ふ[ぱばは]ふをしてあげた/],
        [75,'ヒャド','ヒャドを',true], [76,'あやしいまなざし','あやしいまなざし',true],
        [77,'バンパイアエッジ',/[バハ]ンパイアエッジ/,true]
    ], [...oldSkills, defend, [23,'やくそう','はやくそうを','heal'], [26,'ホイミ','はホイミを','heal'],
        [22,'うっとり','うっとりしている'], [28,'マヒ回復','しびれがきれた'], ...paralysis]);
    registerTextBattle('zilyadama_new_arugo', [2,1], [
        mesmerized,
        [73,'マホトラ','マホトラを'], [74,'スカラ','スカラを'],
        [75,'いなずま','いなずまを',true], [76,'バギ','バギを',true],
        [77,'バギ（暴走）','バギがぼうそうした',true,{replaces:76}]
    ], [...oldSkills, heroHeal, herb, defend, [1001,'メタル斬り','メタル斬り',true]]);
    registerTextBattle('nusisama1_v2_new_arugo', [1], [
        [1,'通常攻撃',/^ぬしさまのこうげさ[！!□]?$/,true],
        [71,'つなみ','つなみを',true], [72,'なぎはらい',/な[ぎざさ]はら/,true]
    ], [...oldSkills, heroHeal, herb, defend, [25,'通常攻撃',/^あのこうげさ[！!□]?$/,true]]);
    registerTextBattle('nusisama2_new_arugo', [2], [critical, mesmerized,
        [69,'つなみ','つなみを',true], [70,'なぎはらい','なぎはら',true]
    ], [...lateSoloAlly, [71,'フバーハ','フバーハを'],
        [45,'一閃づき',/一閃づき|いっせんづき|ねらいすました突き/,true]], true);
    registerTextBattle('isinobanninn', [2], [enemyPsyche,
        [83,'マジックバリア','マジックバリアを'], [84,'スクルト','スクルトを'], [85,'ふみつけ',/おおきな.で.{1,3}[つづ□]けてき[ただ]/,true],
        [86,'じひびき','はげしくゆさぶった',true]
    ], [...middleAlly, magicWater]);
    registerTextBattle('zuo_v2_new_arugo', [2], [
        [83,'あやしいひかり','あやしいひかりを'], [84,'もうどく弾','もうどく弾',true],
        [85,'糸','糸をからみつけ'], [86,'かまいたち','かまいたちを',true]
    ], [...middleAlly, magicWater, [55,'特どくけしそう','特どくけしそうを'], [22,'行動不能','しめつけられてうごけない']]);
    registerTextBattle('anonn_new_arugo', [1], [mesmerized, fireBreath, claws, [84,'おたけび',/お[ただ]けびを/]],
        [...middleAlly, magicWater, gospel, inactive]);
    registerTextBattle('silyarumana_new_arugo', [2], [mesmerized,
        [83,'マジックバリア','マジックバリアを'], [84,'イオラ','イオラを',true],
        [85,'突風','突風を'], [86,'マヌーサ','マヌーサを']
    ], [...middleAlly, magicWater, gospel, inactive]);
    registerTextBattle('erusionn_new_arugo', [2], [mesmerized, enemyPsyche,
        [80,'おうふくビンタ','おうふくビンタ','total',{allowSingle:true}], [81,'ドルクマ','ドルクマを',true],
        [82,'ヒャダルコ','ヒャダルコを',true]
    ], middleAlly);
    registerTextBattle('gadonnko_new_arugo', [1], [mesmerized, critical,
        [17,'やけつくいき','やけつくいき'], [83,'ハートブレイク','ハートブレイクを',true],
        [84,'地面をゆらす','はげしくゆさぶった',true], [85,'シールドアタック',/身がまえつつこう[げけ]き|シールドアタック/,true]
    ], [...middleAlly, moreheal, fullheal, inactive, ...paralysis]);
    registerTextBattle('gureinaru_new_arugo', [1], [fireBreath, claws,
        [82,'ひかりのほのお','光のほのお',true], [162,'いなずま','いなずまを',true]
    ], middleAlly);
    registerTextBattle('goreonn_new_arugo', [1], [mesmerized, enemyPsyche, critical,
        [86,'鉄球','をふりまわした',true]
    ], [...middleAlly, fullheal, moreheal, swift, magicWater]);

    // Two escorts and two Gernick actions. The WASM input uses the three
    // enemy / ally / damage lists, including while a common move is pending.
    registerTextBattle('gerunikku1_new_arugo', [4], [mesmerized,
        [180,'かばう',/かばう|かばった|かばっている/], [181,'かぶと割り',/かぶと[割わ連]り/,true],
        [182,'もろば斬り',/もろば(?:斬|ぎ)り/,true], [173,'スクルト','スクルトを'],
        [183,'メラミ','メラミを',true], [184,'バギマ','バギマを',true],
        [185,'ぶきみなひかり',/ぶきみな(?:ひかり|閃光)/], [186,'メダパニ','メダパニを'],
        [194,'マホカンタ','マホカンタを']
    ], [...lateAlly, ...paralysis, [190,'混乱・金縛り','かなしばりにあってうごけない'],
        [38,'大ぼうぎょ',/こうげきにそなえ身がまえている|大ぼうぎょ/], defend,
        [45,'一閃づき',/一閃づき|いっせんづき|あのねらいすました突き/], [69,'けものづき','けものづき'],
        [70,'きゅうしょづき','きゅうしょづき'], [71,'ザキ','ザキを'], [72,'ザラキ','ザラキを']
    ], true);
    const gernick = getBoss({branch:'gerunikku1_new_arugo'});
    gernick.groupBattle = true;
    // Show the damage without adding a damage token to Gernick's grouped input.
    for (const id of [45, 69, 70]) gernick.actions[id].displayDamage = true;
    const gernickTargets = [null, 'てっこうまじんA', 'ゲルニック将軍', 'てっこうまじんB'];
    for (const id of [25, 44, 45, 69, 70, 71, 72]) gernick.actions[id].targetNames = gernickTargets;
    gernick.spellTargetFor = text => {
        // A cover message identifies the original target before the spell
        // result names the escort. Only the general has a reflecting barrier.
        if (text.includes('ゲルニック将軍をまもった') || text.includes('光のカベに呪文をはねかえされた')) return 2;
        const result = /^(?:ミ[スノ][！□])?(ゲルニック将軍|てっこうまじん[ＡＢAB])(?:にはきかなかった|のいきのねをとめた|に[０-９0-9□]*の?ダメージ|はひらりと|はこうげきをはじきかえした)/.exec(text);
        return result ? gernickTargets.indexOf(result[1].normalize('NFKC')) : null;
    };
    gernick.phrases.push('ぶきみなひかり', 'ゲルニック将軍をまもった', 'にはきかなかった', 'のいきのねをとめた', '光のカベに呪文をはねかえされた');
    gernick.actions[189] = {names:{ja:'混乱・判断不能（あ）'}, ally:true, damage:false};
    gernick.actions[191] = {names:{ja:'混乱・攻撃失敗（あ）'}, ally:true, damage:false, replaces:25};
    gernick.actions[192] = {names:{ja:'混乱・逃走失敗（あ）'}, ally:true, damage:false};

    registerTextBattle('ganasadai1_new_arugo', [1,2], [kafrizz, disruptive,
        [170,'光のタマ','光のタマ','total',{allowSingle:true}], [171,'しんくう波','しんくう波',true]
    ], lateSoloAlly, true);
    registerTextBattle('ganasadai2_new_arugo', [2], [kafrizz, disruptive, critical,
        [172,'はげしいほのお','はげしいほのお',true], [173,'スクルト','スクルトを'],
        [174,'マジックバリア','マジックバリアを']
    ], lateSoloAlly, true);
    registerTextBattle('gilyumei2_new_arugo', [2], [
        [64,'かえん斬り','かえん斬り',true], [65,'マヒャド斬り','マヒャド斬り',true],
        [66,'まじん斬り','まじんのごとく',true], [67,'斬り上げ','斬り上げ',true],
        [68,'さみだれぎり','さみだれぎり','total',{allowSingle:true}]
    ], lateSoloAlly, true);
    registerTextBattle('erugiosu1_new_arugo', [2], [enemyPsyche, skyAttack, laugh, disruptive,
        [161,'バギクロス','バギクロスを',true], [162,'いなずま','いなずまを',true]
    ], lateSoloAlly, true);
    registerTextBattle('barabosu_new_arugo', [2], [critical, kafrizz, disruptive,
        [21,'みとれる',/みとれて|はあに[果見□]とれている/,false,{repeatAfterBlank:true}],
        [72,'イオナズン','イオナズンを',true], [73,'しゃくねつ','しゃくねつ',true]
    ], [...lateSoloAlly.filter(([id]) => ![22,47,48,49,50].includes(id)),
        [45,'一閃づき',/一閃づき|いっせんづき|ねらいすました突き/,true],
        [71,'フバーハ','フバーハを']
    ], true);
    registerTextBattle('baruborosu_new_arugo', [2], [claws, darkBreath,
        [21,'みとれる',/みとれて|はあに[果見□]とれている/,false,{repeatAfterBlank:true}], [84,'おたけび','おたけびを'], [153,'ドルモーア','ドルモーアを',true],
        [154,'やみのはどう','やみのはどう']
    ], lateSoloAlly, true);
    registerTextBattle('erugiosu_new_arugo', [2], [enemyPsyche, critical, kafrizz, skyAttack, disruptive, darkBreath,
        [2,'超高速連打','超高速連打','total',{allowSingle:true}], [5,'じごくのいかずち',/いかずちを|いなずまを/,true],
        [10,'こごえるふぶき','こごえるふぶき',true], [12,'あやしいひとみ',/ひとみがあやしくひかった|あやしいひとみ/],
        [17,'やけつくいき','やけつくいき'], laugh, [41,'めいそう','めいそう'],
        [42,'マダンテ',/マダンテ|まりょくをときはなった/,true], [43,'いのり',/いのりはじめた|いのりを/]
    ], [...bossAlly, ...paralysis,
        [35,'ねむり','ねむっている'], [38,'大ぼうぎょ',/こうげきにそなえ身がまえている|大ぼうぎょ/],
        [40,'眠り回復','目をさました'], [51,'死亡','しんでしまった'],
        [1001,'きゅうしょづき','きゅうしょづき',true,{historyOnly:true}]
    ], true);

    // OCR IDs are local to this battle. Only the command sent to the v9
    // emulator uses its ATTACK_ENEMY=1 / ATTACK_ALLY=25 numbering.
    registerBoss('burudoga_v9_new_arugo', {
        bossName: 'ブルドーガ',
        phrases: ['ガレキを', 'やくそうを', 'ホイミを', 'せいすいを'],
        turnActions: {enemyOdd:1, enemyEven:1, ally:1},
        actions: {
            1:   {names:{ja:'攻撃（あ）', en:'Attack (ally)'}, ally:true, damage:true, commandId:25},
            25:  {names:{ja:'攻撃（ブルドーガ）', en:'Attack (Hexagoon)'}, ally:false, damage:true, commandId:1},
            150: {names:{ja:'ガレキ', en:'Rubble'}, ally:false, damage:true},
            23:  {names:{ja:'やくそう', en:'Medicinal herb'}, ally:true, damage:false},
            26:  {names:{ja:'ホイミ', en:'Heal'}, ally:true, damage:false},
            27:  defendAction,
            53:  {names:{ja:'にげる', en:'Flee'}, ally:true, damage:false},
            151: {names:{ja:'せいすい', en:'Holy water'}, ally:true, damage:true}
        },
        // Confirm the action, not every character in the surrounding text.
        // A name alone also appears on damage lines; require an attack cue.
        actionFor(str) {
            // Only the ally defends here. The short あは row can disappear
            // or misread as あぱ while the entire second line stays legible.
            if (/^.{0,2}身をまもってい?る/.test(str)) return 27;
            if (str.includes('ガレキ')) return 150;
            if (str.includes('やくそう')) return 23;
            if (str.includes('ホイミを') && !healPowerUp.test(str)) return 26;
            if (str.includes('にげ') || str.includes(failedFlee)) return 53;
            if (str.includes('せいすい')) return 151;
            if (!str.includes('こう')) return null;
            const ally = str.includes('あの');
            const enemy = str.includes('ブル');
            return ally === enemy ? null : ally ? 1 : 25;
        },
        setup({register, submit, guard}) {
            register(str => {
                const id = this.actionFor(str);
                if (id != null) submit(id);
                else if (str.includes('ひらりと')) guard('mikawasi.png');
            });
        },
        encode: buildGroupedInput
    });

    const pandermCues = [
        ['ボミオス',70], ['ルカナン',71], ['あまいいき',72], ['特やくそう',50],
        ['特どくけしそう',55], ['ねむっている',35], ['目をさました',40], [failedFlee,53],
        ['ミラクルソード',54], ['アクロバットスターになった',56], ['ドラゴン斬り',73]
    ];
    registerBoss('bilyouma_new_arugo', {
        bossName: '病魔パンデルム',
        phrases: [...pandermCues.map(([cue]) => cue), heroHeal[2], 'ヒャドを', 'ヒャダルコを', 'バギをとなえた'],
        turnActions: {enemyOdd:2, enemyEven:2, ally:1},
        actions: {
            1:  {names:{ja:'攻撃（病魔パンデルム）', en:'Attack (Ragin’ Contagion)'}, ally:false, damage:true},
            25: {names:{ja:'攻撃（あ）', en:'Attack (ally)'}, ally:true, damage:true},
            26: {names:{ja:'ホイミ（あ）', en:'Heal (ally)'}, ally:true, damage:false},
            27: defendAction,
            35: {names:{ja:'ねむっている', en:'Asleep'}, ally:true, damage:false},
            40: {names:{ja:'眠り回復', en:'Wake up'}, ally:true, damage:false},
            50: {names:{ja:'特やくそう', en:'Special medicine'}, ally:true, damage:false},
            53: {names:{ja:'にげる', en:'Flee'}, ally:true, damage:false},
            55: {names:{ja:'特どくけしそう', en:'Special antidote'}, ally:true, damage:false},
            54: {names:{ja:'ミラクルソード', en:'Miracle Slash'}, ally:true, damage:true},
            56: {names:{ja:'アクロバットスター', en:'Acrobat Star'}, ally:true, damage:false},
            57: {names:{ja:'ヒャダルコ', en:'Crackle'}, ally:true, damage:true},
            73: {names:{ja:'ドラゴン斬り', en:'Dragon Slash'}, ally:true, damage:true},
            75: {names:{ja:'ヒャド', en:'Crack'}, ally:true, damage:true},
            85: {names:{ja:'バギ', en:'Woosh'}, ally:true, damage:true},
            70: {names:{ja:'ボミオス', en:'Deceleratle'}, ally:false, damage:false},
            71: {names:{ja:'ルカナン', en:'Kasap'}, ally:false, damage:false},
            72: {names:{ja:'あまいいき', en:'Sweet breath'}, ally:false, damage:false}
        },
        actionFor: pandermAction,
        setup: bilyouma
    });

    function pandermAction(str) {
        if (allyHit[2].test(stripAllyPrefixNoise(str))) return 25;
        if (str.includes('パンデルムの') && enemyHit[2].test(str)) return 1;
        if (defendCue.test(str)) return 27;
        if (str.startsWith('あは')) {
            if (str.includes(heroHeal[2]) && !healPowerUp.test(str)) return heroHeal[0];
            if (str.includes('ヒャドを')) return 75;
            if (str.includes('ヒャダルコを')) return 57;
            if (str.includes('バギを')) return 85;
        }
        return pandermCues.find(([cue]) => str.includes(cue))?.[1] ?? null;
    }

    function bilyouma({register, submit, guard, getBattleState}) {
        register(str => {
            const id = pandermAction(str);
            if (id == null) return;
            if (id === 40) {
                const state = getBattleState?.();
                const last = state?.history.at(-1);
                // A hit after the hero acted only ends sleep. Before the hero
                // acts it cancels that slot, logged as SLEEPING by this BE.
                if (last?.actionId === 1 && last.damage > 0) {
                    if (state.slot > 1 && !state.history.some(a => a.turn === state.turn && a.actionId === 35)) submit(35);
                    return;
                }
            }
            submit(id);
            if (id !== 1 && id !== 25) return;
            register.await(str => {
                if (str.includes('ひらりと')) guard('mikawasi.png');
                else if (str.includes('はじきかえした')) guard('guard.png');
                else return str.includes('のダメージ');
                return true;
            });
        });
    }

    function erugiosu(profile, {register, submit, getBattleState, finishBattle}) {
        // ふかいねむりにおそわれた / うごけなくなった report infliction,
        // not a lost action. Only ねむっている / うごけない consume the slot.
        let sleeping = false, afterHit = false;
        register(text => {
            const id = profile.actionFor(text);
            if (text.includes('ふかいねむりにおそわれた') || id === 35) sleeping = true;
            const wokeOnHit = afterHit;
            // A spell or breath can precede a natural wake on the next turn.
            afterHit = sleeping && text.startsWith('あは') && text.includes('のダメージをうけた') &&
                [1, 2, 5, 6, 8].includes(getBattleState?.().history.at(-1)?.actionId);
            if (id == null) return;
            if (id !== 35 && id !== 40 && id !== 51) {
                if (profile.actions[id].ally) sleeping = false;
                return submit(id);
            }

            const state = getBattleState?.();
            const turn = state?.history.filter(entry => entry.turn === state.turn) ?? [];
            const acted = turn.some(entry => profile.actions[entry.actionId].ally);
            if (id === 40) {
                if (!sleeping) return;
                sleeping = false;
                // Slot 1 after a hit means the previous turn was already full.
                if (!wokeOnHit) submit(40);
                else if (state?.slot > 1 && !acted) submit(46);
            } else if (id === 51) {
                // A lethal enemy hit ends the battle before the pending hero slot.
                finishBattle();
            } else {
                // Enemy-first マダンテ → ひとみ hides 大ぼうぎょ. Only the
                // reduced damage (1/10) confirms it; sleep still carries over.
                const defended = turn.some(a => a.actionId === 42 && a.damage > 0 && a.damage <= 18);
                submit(defended && !acted ? 38 : 35);
            }
        });
    }

    // Only repair holes, never overwrite a recognized glyph. A phrase must
    // match at least 75% of its positions and all visible characters. Competing
    // readings (e.g. ベホイ□を) and numeric positions stay unresolved.
    function completeText(text, phrases, previous) {
        if (!text.includes('□')) return text;
        const votes = new Map();
        function consider(phrase, start) {
            let holes = 0;
            for (let i=0; i<phrase.length; i++) {
                const ch = text[start+i];
                if (ch === '□') holes++;
                else if (ch !== phrase[i]) return;
            }
            if (!holes || holes*4 > phrase.length) return;
            for (let i=0; i<phrase.length; i++) {
                const pos = start+i, ch = phrase[i];
                if (text[pos] !== '□' || ch === '□') continue;
                const conflict = votes.has(pos) && votes.get(pos) !== ch;
                votes.set(pos, conflict || /[0-9０-９]/.test(ch) ? '□' : ch);
            }
        }
        for (const phrase of phrases) {
            for (let start=0; start<=text.length-phrase.length; start++) consider(phrase,start);
        }
        if (previous?.length === text.length) consider(previous,0);
        return text.replace(/□/g, (_,pos) => votes.get(pos) ?? '□');
    }

    // OBS can move the screen a few pixels or scale it slightly. Strong edges
    // of the white strokes repeat on the DS dot grid. Their phase locates the
    // grid modulo one dot; the font below disambiguates whole-dot shifts.
    function edgePhase(edges, origin, step) {
        const omega = 2*Math.PI/step;
        let re=0, im=0, total=0;
        for (let i=0; i<edges.length; i++) {
            if (!edges[i]) continue;
            const angle = (origin+i)*omega;
            re += edges[i]*Math.cos(angle);
            im += edges[i]*Math.sin(angle);
            total += edges[i];
        }
        return {step, shift:Math.atan2(im,re)/omega, strength:total ? Math.hypot(re,im)/total : 0};
    }
    // Keep both 2x2 samples and the half-pixel retry inside the fixed crop.
    function fitsCrop(step, dy) {
        return 154.5*step+dy>=crop.y+1 && 184.5*step+dy<crop.y+crop.h-.5;
    }
    function estimateLayout(pixels, channels, dict, scene, dim) {
        const xs = new Float32Array(crop.w), ys = new Float32Array(crop.h);
        const stride = crop.w*channels;
        let energy = 0;
        for (let y=1; y<crop.h; y++) {
            for (let x=1,i=y*stride+channels+1; x<crop.w; x++,i+=channels) {
                const v=pixels[i], left=pixels[i-channels], above=pixels[i-stride];
                if (Math.max(v,left,above)<140) continue;
                xs[x] += Math.max(0,Math.abs(v-left)-24);
                ys[y] += Math.max(0,Math.abs(v-above)-24);
            }
            energy += ys[y];
        }
        if (energy<6000) return null;
        const normal = edgePhase(xs,crop.x,pitch);
        if (!normal.strength) return null;
        let best = normal;
        for (let w=944; w<=976; w++) {
            const fit = edgePhase(xs,crop.x,w/256);
            if (fit.strength>best.strength) best=fit;
        }
        // Compression weakens horizontal periodicity. Prefer the calibrated
        // 960px pitch in that case, but still allow camera translation.
        const {step,shift} = best.strength>.35 ? best : normal;
        const vertical = edgePhase(ys,crop.y,step);
        if (vertical.strength<.15) return null;
        let winner = null, high = 0;
        for (let n=-5; n<=5; n++) {
            const dy = vertical.shift+n*step;
            if (!fitsCrop(step,Math.round(dy))) continue;
            // Start two dots early so a left shift cannot clip the first glyph.
            const layout = {step,dx:shift-2*step,dy:Math.round(dy)};
            for (const row of [0,1]) {
                const cols = sample(pixels,channels,row,{scene,dim,layout});
                const {glyphs} = decode(dict,cols,{confidence:.8});
                if (glyphs.length<3 || glyphs[0].x>4) continue;
                const score = glyphs.reduce((s,g)=>s+g.iou,0);
                if (score>high) {
                    high = score;
                    winner = {dx:Math.round(shift+(glyphs[0].x-2)*step),dy};
                }
            }
        }
        if (!winner) return null;
        // Check neighbouring scale estimates around the centre of the text
        // band. OBS resampling sometimes spreads the peak over multiple widths.
        let result = null;
        for (const dw of [0,-1,1,-2,2]) {
            const delta = dw/256, adjusted = step+delta;
            const dx = Math.round(winner.dx-128*delta), dy = Math.floor(winner.dy-169*delta);
            if (!fitsCrop(adjusted,dy)) continue;
            const layout = {step:adjusted,dx,dy};
            const rows = [0,1].map(row=>decode(dict,sample(pixels,channels,row,{scene,dim,layout}),{}));
            const score = glyphQuality(rows);
            if (!result || score>result.score) result = {layout,score};
        }
        return result;
    }
    function glyphQuality(rows) {
        // Prefer clean glyphs over a larger number of marginal guesses.
        let score = 0;
        for (const row of rows) for (const g of row.glyphs) score += g.iou**4;
        return score;
    }

    // readRows accepts GlyphLab rows and a video timestamp in seconds. Return
    // inputs for handlePendingDamages / acceptCandidate; never write history here.
    function createReader(mode, _unused, getBattleState, branch, selectBattle) {
        let profile = typeof mode === 'object' ? mode : null;
        if (!profile && !selectBattle && mode !== 'bilyouma') throw Error('Unknown OCR profile: ' + mode);
        const commonDict = new BattleSet(commonBattle);
        let dict, armorDict;
        const selected = sceneForBranch(branch ?? mode);
        let scene, dim, pendingScene, entranceSince, lastEntranceAt, recognize, damageRetries, layout;
        function useScene(next, dark=false) {
            scene = next;
            dim = dark;
            dict = scene === battleThresholds.killerArmor ? (armorDict ??= new BattleSet(battle)) : commonDict;
            const bossName = mode === 'bilyouma' ? '病魔パンデルム' : profile?.bossName;
            const options = {bossName, scene, dim, layout};
            recognize = recognizer(dict, options);
            damageRetries = [recognizer(dict, {...options, light:195}), recognizer(dict, {...options, dy:-.5})];
            // A layout fitted on an earlier message can lose a digit at the
            // sampling boundary. Recheck the original grid for Ishudar hits.
            if (scene === battleThresholds.yo2) {
                damageRetries.push(recognizer(dict, {scene,dim}), recognizer(dict, {scene,dim,dy:-.5}));
            }
            // ジャダーマの暗転中は左端の背景が反撃ダメージの百の位に重なる。
            if (scene === battleThresholds.zilyadama && dim) {
                damageRetries.push(recognizer(dict, {...options, light:225}));
            }
            // The lit floor can hide the hit preceding Defend on a scaled capture.
            if (scene === battleThresholds.burudoga && !dim) {
                damageRetries.push(recognizer(dict, {...options, dy:.5}));
            }
        }
        let registry, battleRules, numeric, previous, lastTime, shown, candidate, matches, text, lastAction, lastActionAt, defeated;
        let phrases, lastRaw, healing;
        const hit = (slot, file) => { matches[slot] = {slot, file, score:1}; };
        function resetRules() {
            registry?.cancel();
            numeric = tracker();
            healing = tracker();
            defeated = false;
            previous = shown = lastRaw = '';
            phrases = new Set([profile?.bossName, ...(profile?.phrases ?? []), failedFlee,
                ...(profile?.actions[27] ? ['身をまもってる', '身をまもっている'] : []),
                'のこうげき', 'こうげきりょく', 'しゅびりょく', 'をとなえた', 'をはなった',
                'をつかった', 'のダメージ', 'ダメージをうけた', 'ダメージをうけない',
                'ひらりと身をかわした', 'はじきかえした', 'あのカウンター！', 'キズがかいふくした'
            ].filter(phrase => phrase?.length >= 4));
            lastAction = null;
            lastActionAt = lastTime = -Infinity;
            registry = createRegistry(id => {
                if (profile && (!Number.isInteger(id) || !Object.hasOwn(profile.actions, id))) {
                    throw Error('Unregistered OCR action: ' + id);
                }
                candidate = {kind:'action', actionId:id, score:1, detail:text};
            });
            const guard = (file = 'guard.png') => hit('main', file);
            battleRules = profile?.setup({...registry, guard, getBattleState, finishBattle:() => { defeated = true; }});
            if (!profile && mode === 'bilyouma') bilyouma({...registry, guard});
        }
        function reset() {
            layout = null;
            useScene(selectBattle && scene ? scene : selected);
            pendingScene = null;
            lastEntranceAt = -Infinity;
            resetRules();
        }
        reset();
        function readRows(rows, time, _unused, pixels, channels, level) {
            if (time < lastTime) reset();
            const lines = rows.map(row => row.text.replace(/\s+/g,''));
            let entrance = null;
            if (time > lastTime) {
                const next = sceneForEntrance(lines,selected,pixels,channels,dict,layout);
                // Both forms of Ganasadai start on the same dark floor. Wait for
                // the fade-in before choosing the form, then latch the whole message.
                if (!next || next[0] !== pendingScene?.[0] || time-lastTime > .35) entranceSince = time;
                const fading = pixels && next?.[0] === '暗黒皇帝ガナサダイ' && time-entranceSince < .55;
                if (next && next === pendingScene && time-lastTime <= .35 && !fading) {
                    if (next[0] !== scene?.[0] || time-lastEntranceAt > .5) {
                        entrance = sceneKeys.get(next);
                        if (selectBattle) {
                            profile = selectBattle(next);
                            resetRules();
                        }
                        useScene(next,level < next[1]);
                    }
                    lastEntranceAt = time;
                }
                pendingScene = next;
            }
            // Use only the raw adjacent frame, never propagate a correction.
            // Entrance detection and numeric(rows,time) both use the original rows.
            const raw = lines.join('');
            const adjacent = time > lastTime && time-lastTime <= .35;
            text = profile ? completeText(raw, phrases, adjacent ? lastRaw : '') : raw;
            // Normalize the false handakuten for every battle before matching and display.
            text = text.replaceAll('あぱ', 'あは');
            if (time !== lastTime) lastRaw = raw;
            // A failed pixel check is not permission to guess from 病魔 alone.
            if (mode === 'bilyouma' && text.includes('病魔') && !text.includes('病魔パンデルム')) text = '';
            matches = {};
            candidate = null;
            // Result cues must agree even if the actor or punctuation flickers.
            // A counter's following damage belongs to the counter, not the missed hit.
            const counter = profile && /^あのカウンター！/.test(text);
            const guarded = counter || (profile && /ひらりと|はじきかえした|ミ[スノ][！□].*ダメージを(?:うけない|あたえられない)/.test(text));
            const key = counter ? 'counter' : guarded ? 'guard' : profile?.actionFor?.(text) ?? text;
            const stable = adjacent && key === previous;
            // The number tracker can confirm a hit even if the trailing punctuation flickers.
            // Require the target itself, not the entire result line, to agree twice.
            const target = adjacent && typeof previous === 'string' && profile?.targetFor?.(text);
            const sameTarget = target && target === profile.targetFor(previous);
            if (time !== lastTime) {
                lastTime = time;
                previous = key;
            }
            const damage = numeric(rows,time);
            // みとれる has no result line; a stable blank separates two consecutive actions.
            if (damage || (stable && !text && (time-lastActionAt > .5 || profile?.actions[lastAction]?.repeatAfterBlank))) lastAction = null;
            if (stable && text && key === shown && lastAction != null) lastActionAt = time;
            // Keep the finished history visible without appending actions from
            // unrelated encounters while waiting for the next boss entrance.
            if (stable && selectBattle && profile?.bossName && !profile.groupBattle && text.includes(profile.bossName+'をたおした')) defeated = true;
            if (stable && !defeated && key !== shown) {
                shown = key;
                if (text && !candidate) {
                    // A result can name a reinforcement even on a shield block or miss.
                    const target = battleRules?.targetFor?.(text) ?? profile?.spellTargetFor?.(text);
                    if (target) matches.spellTarget = target;
                    if (guarded) {
                        hit('main',text.includes('ひらりと') ? 'mikawasi.png' : 'guard.png');
                        if (counter) matches.main.counter = true;
                    } else {
                        registry.dispatch(text);
                    }
                    // A few corrupt frames in the middle of こうげき are not
                    // another attack. A result (including a dodge) releases it.
                    const id = candidate?.actionId;
                    if (id != null) {
                        if (id === lastAction) candidate = null;
                        else if (profile?.actions[id]?.replaces != null) candidate.replaces = profile.actions[id].replaces;
                        lastAction = id;
                        lastActionAt = time;
                    } else if (matches.main || !text.includes('□')) {
                        lastAction = null;
                    }
                }
            }
            const damageReadings = damage ? {[damage.sum ? 'damage2' : 'damage1']:sameTarget ? {...damage, target} : damage} : {};
            const memoEnded = defeated || (stable && text === 'あはしんでしまった！');
            return {text, candidate, matches, damageReadings, entrance, memoEnded, scene:sceneKeys.get(scene) ?? null};
        }
        // Same 864x136 crop as vision_solver.html, from the unscaled camera frame.
        function readFrame(pixels, time, healPixels, channels = 4) {
            if (time < lastTime) reset();
            if (pixels.length !== crop.w*crop.h*channels) throw Error('入力サイズが不正です');
            const level = backgroundLevel(pixels,channels);
            // Hysteresis: a few levels of video noise must not flip presets.
            const margin = lastTime===-Infinity ? 0 : 5;
            if (scene && (dim ? level>=scene[1]+margin : level<scene[1]-margin)) useScene(scene,!dim);
            let rows = recognize(pixels,channels);
            // Keep a good fit across messages. Only a clear improvement in raw
            // glyphs may move the grid; never feed trials to the event trackers.
            const current = glyphQuality(rows);
            if (!layout || current<2 || rows.some(r=>r.text.includes('□'))) {
                const next = estimateLayout(pixels,channels,dict,scene,dim);
                if (next && next.score>current+.5) {
                    layout = next.layout;
                    useScene(scene,dim);
                    rows = recognize(pixels,channels);
                } else if (!layout && current>=3) {
                    layout = {step:pitch,dx:0,dy:0};
                }
            }
            // The escape dialog starts above the crop. Its second line sits at
            // DS y=166, between the normal rows (154, 172). Read just the
            // complete failure phrase, not a partial にげ or a menu option.
            if (profile && !defeated && rows.every(r => r.glyphs.length < 2 && !r.damage)) {
                const cols = sample(pixels,channels,0,{scene,dim,layout,dy:12*(layout?.step ?? pitch)});
                const dialog = decode(dict,cols.subarray(35,35+12*failedFlee.length),{});
                if (dialog.text === failedFlee) rows.push(dialog);
            }
            // Bright backgrounds can obscure the suffix. Retry the pixel check,
            // never substitute digits parsed from the recognized string.
            if (!rows.some(r => r.damage) && rows.some(r => /[０-９][の□].*ダ/.test(r.text))) {
                // A half-pixel phase shift recovers strokes near the sampling
                // boundary on bright floors. Still require the suffix and two frames.
                for (const retry of damageRetries) {
                    const alternate = retry(pixels,channels);
                    if (!alternate.some(row => row.damage)) continue;
                    rows.forEach((row,i) => { row.damage = alternate[i].damage; });
                    break;
                }
            }
            const result = readRows(rows.filter(r=>r.glyphs.length>=2 || r.damage),time,undefined,pixels,channels,level);
            let amount = null;
            if (healPixels?.length && !result.candidate && !result.entrance) {
                if (/キ[ズス][がか]かいふく/.test(result.text)) amount = readHeal(healPixels,channels,layout);
                else if (result.text.includes('なにもおこらなかった')) amount = {value:0};
            }
            const confirmed = healing(amount ? [{damage:amount}] : [],time);
            if (confirmed) result.damageReadings.heal = confirmed;
            return {...result, dim, backgroundLevel:level};
        }
        return {
            readFrame, readRows, reset,
            get enemyActionsForTurn() { return battleRules?.enemyActionsForTurn; },
            get formationBranch() { return battleRules?.formationBranch; },
            get scene() { return sceneKeys.get(scene) ?? null; },
            get profile() { return profile; }
        };
    }

    // Without a definition the GUI is a read-only OCR preview.
    function createBattleReader(emulator, getBattleState) {
        let current = emulator;
        const reader = createReader(getBoss(current), null, getBattleState, emulator?.branch, scene => {
            current = emulatorForScene(scene, emulator);
            return getBoss(current);
        });
        return {
            readFrame:reader.readFrame, readRows:reader.readRows, reset:reader.reset,
            get enemyActionsForTurn() { return reader.enemyActionsForTurn; },
            get formationBranch() { return reader.formationBranch; },
            get scene() { return reader.scene; },
            get profile() { return reader.profile; },
            get emulator() { return current; }
        };
    }

    return {BattleSet, Dictionary, signature, crop, healCrop, statusCrop, readBattleStatus, screen, recognizer, decode, sample, tracker, battle, battleThresholds,
        createRegistry, createReader, buildEarlyInput, buildGroupedInput, registerBoss, getBoss, createBattleReader};
})();

if (typeof module !== "undefined") module.exports = VisionNew;
