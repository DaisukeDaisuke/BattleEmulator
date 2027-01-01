# DQIX Solo Travel Battle Emulator

![DQIX Battle Emulator](./image/dark-card.svg#gh-dark-mode-only)
![DQIX Battle Emulator](./image/light-card.svg#gh-light-mode-only)

- Reverse engineering of the Japanese version of Dragon Quest IX
- Algorithmic combinatorial optimization in C++
- Native and WebAssembly implementations
- Open source, developed for solo RTA (real-time attack) players
- 25 battle branches and 34 published configurations

## What is our goal?

Given what has happened in a battle, determine which random numbers the game is using, and then find a sequence of commands that wins the battle.

The difficulty is that these are two completely different computational problems.

To identify a seed, we execute the **same commands with many different seeds**.
To find a strategy, we execute **many different commands with the same seed**.

A fast implementation of the former does not necessarily make the latter easy. Even when we know the entire random number sequence, we do not necessarily know which of those numbers the game will use next. The choice of a command can change the consumption of random numbers, the state of the battle, and consequently the rest of the fight.

Our goal is to reproduce battles accurately enough to use the emulator on actual hardware and to find good strategies fast enough for use during a real battle. Finding a winning sequence and proving that it is optimal are separate problems.

## Quick Start

### Try Online!

Run the battle emulator on your CPU in your browser!

**[Open Battle Emulator](https://daisukedaisuke.github.io/BattleEmulator/)** · [Usage guide (Japanese)](./GUIDE.md)

### Supported Battles

| Boss | Example |
|---|---|
| Wight Knight (なぞの黒騎士) | [Lv8][knight] |
| Morag (妖女イシュダル) | [Lv10][morag] |
| Ragin' Contagion (病魔パンデルム) | [Lv15][panderm] |

The examples already contain a sequence of observed actions and damage values. For Wight Knight and Ragin' Contagion, disable phase filtering to search the entire specified time interval. Morag is a useful example for comparing the full-range and phase-filtered searches.

<details>
<summary>All supported battles (25 branches, 34 configurations)</summary>

The battle name links to the C++ implementation. The configuration links to the browser version.

| Battle / C++ source | Online configuration | Example |
|---|---|---|
| [スライム戦](https://github.com/DaisukeDaisuke/BattleEmulator/tree/slime_new_arugo) | [シード照合のみ](https://daisukedaisuke.github.io/BattleEmulator/?emu=slime) | |
| [ブルドーガ](https://github.com/DaisukeDaisuke/BattleEmulator/tree/burudoga_v9_new_arugo) | Lv2 [盾あり](https://daisukedaisuke.github.io/BattleEmulator/?emu=burudoga_lv2_tate_soldier) / [せいすいなし](https://daisukedaisuke.github.io/BattleEmulator/?emu=burudoga_lv2_tate_soldier_no_seisui) · Lv4 [盾あり](https://daisukedaisuke.github.io/BattleEmulator/?emu=burudoga_v9_tate) / [盾なし](https://daisukedaisuke.github.io/BattleEmulator/?emu=burudoga_v9_no_tate) | |
| [なぞの黒騎士](https://github.com/DaisukeDaisuke/BattleEmulator/tree/reokonn_lv8_new_arugo) | [Lv6](https://daisukedaisuke.github.io/BattleEmulator/?emu=reo_lv6) / [Lv7](https://daisukedaisuke.github.io/BattleEmulator/?emu=reo_lv7) / [Lv8](https://daisukedaisuke.github.io/BattleEmulator/?emu=reokonn_v6) | [Lv8・全範囲][knight] |
| [妖女イシュダル](https://github.com/DaisukeDaisuke/BattleEmulator/tree/yo2_lv5_algorithm_v4) | [標準](https://daisukedaisuke.github.io/BattleEmulator/?emu=isilyudaru_v6) | [位相比較][morag] |
| [メタルスライム](https://github.com/DaisukeDaisuke/BattleEmulator/tree/metaru_new_arugo) | [1対1](https://daisukedaisuke.github.io/BattleEmulator/?emu=metaru) | |
| [病魔パンデルム](https://github.com/DaisukeDaisuke/BattleEmulator/tree/bilyouma_new_arugo) | [標準](https://daisukedaisuke.github.io/BattleEmulator/?emu=bilyouma_v6) | [全範囲][panderm] |
| [魔神ジャダーマ](https://github.com/DaisukeDaisuke/BattleEmulator/tree/zilyadama_new_arugo) | [たまはがね](https://daisukedaisuke.github.io/BattleEmulator/?emu=zilyadama_v6_tamahane) / [はがね](https://daisukedaisuke.github.io/BattleEmulator/?emu=zilyadama_v6_hagane) | |
| [ぬしさま 1](https://github.com/DaisukeDaisuke/BattleEmulator/tree/nusisama1_v2_new_arugo) | [たまはがね](https://daisukedaisuke.github.io/BattleEmulator/?emu=nusisama1_v6_tamahane) / [はがね](https://daisukedaisuke.github.io/BattleEmulator/?emu=nusisama1_v6_hagane) | |
| [石の番人](https://github.com/DaisukeDaisuke/BattleEmulator/tree/isinobanninn) | [標準](https://daisukedaisuke.github.io/BattleEmulator/?emu=isinobannninn_v6) | |
| [妖毒虫ズオー](https://github.com/DaisukeDaisuke/BattleEmulator/tree/zuo_v2_new_arugo) | [標準](https://daisukedaisuke.github.io/BattleEmulator/?emu=zuo_v6) | |
| [アノン](https://github.com/DaisukeDaisuke/BattleEmulator/tree/anonn_new_arugo) | [標準](https://daisukedaisuke.github.io/BattleEmulator/?emu=anonn_v6) | |
| [呪幻師シャルマナ](https://github.com/DaisukeDaisuke/BattleEmulator/tree/silyarumana_new_arugo) | [標準](https://daisukedaisuke.github.io/BattleEmulator/?emu=silyarumana_v6) | |
| [魔教師エルシオン](https://github.com/DaisukeDaisuke/BattleEmulator/tree/erusionn_new_arugo) | [標準](https://daisukedaisuke.github.io/BattleEmulator/?emu=erusionn_v6) | |
| [大怪像ガドンゴ](https://github.com/DaisukeDaisuke/BattleEmulator/tree/gadonnko_new_arugo) | [標準](https://daisukedaisuke.github.io/BattleEmulator/?emu=gadonngo_v6) | |
| [グレイナル](https://github.com/DaisukeDaisuke/BattleEmulator/tree/gureinaru_new_arugo) | [標準](https://daisukedaisuke.github.io/BattleEmulator/?emu=gureinaru_v6) | |
| [ゴレオン将軍](https://github.com/DaisukeDaisuke/BattleEmulator/tree/goreonn_new_arugo) | [標準](https://daisukedaisuke.github.io/BattleEmulator/?emu=goreonn_v6) | |
| [ゲルニック将軍](https://github.com/DaisukeDaisuke/BattleEmulator/tree/gerunikku1_new_arugo) | [初戦・お供2体](https://daisukedaisuke.github.io/BattleEmulator/?emu=gerunikku1_gouketu) | |
| [ギュメイ将軍](https://github.com/DaisukeDaisuke/BattleEmulator/tree/gilyumei2_new_arugo) | [初戦](https://daisukedaisuke.github.io/BattleEmulator/?emu=gilyumei1_v6) / [再戦](https://daisukedaisuke.github.io/BattleEmulator/?emu=gilyumei2_v6) | |
| [暗黒皇帝ガナサダイ 1](https://github.com/DaisukeDaisuke/BattleEmulator/tree/ganasadai1_new_arugo) | [第1形態](https://daisukedaisuke.github.io/BattleEmulator/?emu=ganasadai1_gouketu) | |
| [暗黒皇帝ガナサダイ 2](https://github.com/DaisukeDaisuke/BattleEmulator/tree/ganasadai2_new_arugo) | [第2形態](https://daisukedaisuke.github.io/BattleEmulator/?emu=ganasadai2_gouketu) | |
| [キラーアーマー](https://github.com/DaisukeDaisuke/BattleEmulator/tree/kira_ama_new_arugo) | [増援あり](https://daisukedaisuke.github.io/BattleEmulator/?emu=kira_ama) | |
| [堕天使エルギオス 1](https://github.com/DaisukeDaisuke/BattleEmulator/tree/erugiosu1_new_arugo) | [初戦](https://daisukedaisuke.github.io/BattleEmulator/?emu=erugiosu_1_gouketu) | |
| [闇竜バルボロス](https://github.com/DaisukeDaisuke/BattleEmulator/tree/baruborosu_new_arugo) | [標準](https://daisukedaisuke.github.io/BattleEmulator/?emu=baruborosu_gouketu) | |
| [堕天使エルギオス 2](https://github.com/DaisukeDaisuke/BattleEmulator/tree/erugiosu_new_arugo) | [gouketu](https://daisukedaisuke.github.io/BattleEmulator/?emu=erugiosu_gouketu) / [super](https://daisukedaisuke.github.io/BattleEmulator/?emu=erugiosu_super) | |
| [ぬしさま 2](https://github.com/DaisukeDaisuke/BattleEmulator/tree/nusisama2_new_arugo) | [再戦](https://daisukedaisuke.github.io/BattleEmulator/?emu=nusisama2_v6) | |

The current deployment manifest is available at [emulators.json](https://daisukedaisuke.github.io/BattleEmulator/emulators.json).

</details>

[knight]: https://daisukedaisuke.github.io/BattleEmulator/?emu=reokonn_v6&offset=15&range=4&input=0+1+33+b+7+20+a14+16+h34+14+a58
[morag]: https://daisukedaisuke.github.io/BattleEmulator/?emu=isilyudaru_v6&offset=15&range=2&input=0+2+23+a16+10+a16+11+a16+11+a16+h32+y+11+a16
[panderm]: https://daisukedaisuke.github.io/BattleEmulator/?emu=bilyouma_v6&offset=15&range=2&input=0+5+45+a24+b+11+a25+12+13+a23+10+11

## Q&A

### How can we brute-force a 48-bit seed in less than a second?

We do not actually search 2^48 seeds.

The initial seed of the C table consists of the lower 16 bits of a hardware timer and the upper 32 bits of a software counter. The timer begins to advance with the game. The relevant clock is divided by 64.

```math
f = \frac{33{,}513{,}982}{64} = 523{,}655.96875\ \text{ticks/s}
```

If the player knows when the battle began, most of the 48-bit seed space is irrelevant. A search interval of 2 seconds contains approximately one million candidates, rather than 281 trillion.

For example, the [Morag demo][morag] contains an input time of 143 seconds. With an offset of 15 seconds and a 2-second search interval, the timer is searched from 127 to 129 seconds:

```text
floor(127 × 523655.96875) = 66,504,308
floor(129 × 523655.96875) = 67,551,619

[66,504,308, 67,551,619) = 1,047,311 candidates
```

![Morag: the full scan checks 1,047,311 seeds and the fixed phase checks 7,684. Both match only seed 66960167.](./image/qa/seed-window-dark.svg#gh-dark-mode-only)
![Morag: the full scan checks 1,047,311 seeds and the fixed phase checks 7,684. Both match only seed 66960167.](./image/qa/seed-window-light.svg#gh-light-mode-only)

[Timer constants](./public/app.js#L52-L65) · [Time to seed range](./public/app.js#L1437-L1463) · [WASM build 52686110500-1](#benchmark) · [Run this example][morag]

Each candidate is executed until the first disagreement with the observed battle. There is no reason to simulate the next ten turns of a seed that already produced the wrong damage on the first turn.

It is also important **not to stop at the first matching seed**. A short observation can be reproduced by several seeds. The first match is not necessarily the correct one.

### Can we avoid searching most of those one million seeds?

The [Morag demo][morag] has **1,047,311** possible timer ticks in two seconds. On a real DS, the game reads the timer at nearly the same point in each frame. Checking only the ticks close to that point leaves **7,684** candidates. Both searches find the same seed, `66960167`.

**How far apart are two frames?**

The timer advances once every 64 system clock cycles. The display takes 355 × 263 × 6 = 560,190 cycles per frame. Dividing 560,190 by 64 gives the number of timer ticks in one frame, $P$. The clock rate cancels out:

```math
f_{\mathrm{timer}}=\frac{33,513,982}{64}=523,655.96875\ \mathrm{ticks/s}
```

```math
T_{\mathrm{frame}}=\frac{355\cdot263\cdot6}{33,513,982}
                 \simeq0.016715\ \mathrm{s}
```

```math
P=f_{\mathrm{timer}}T_{\mathrm{frame}}
 =\frac{560190}{64}=\frac{280095}{32}=8752.96875\ \mathrm{ticks}
```

If we simply round $P$ to 8753, we introduce the following error after $n$ frames:

```math
\epsilon(n)=n\left(8753-\frac{280095}{32}\right)=\frac{n}{32}
```

Rounding up adds just 1/32 of a tick per frame. After 1,024 frames (17.1 seconds), the predicted boundary is already 32 ticks late. That is the entire margin on one side of our first search window.

![Rounding the frame length to 8,753 ticks adds 32 ticks of error after 1,024 frames. The exact period has no rounding drift.](./image/qa/frame-drift-dark.svg#gh-dark-mode-only)
![Rounding the frame length to 8,753 ticks adds 32 ticks of error after 1,024 frames. The exact period has no rounding drift.](./image/qa/frame-drift-light.svg#gh-light-mode-only)

[Clock and frame constants](./public/app.js#L52-L65) · [Integer frame arithmetic](./public/app.js#L1465-L1480)

**How close is a seed to the nearest frame boundary?**

We measure time in units of 1/32 tick. One frame is then exactly 280,095 units, and seed $S$ is at $32S$. Dividing by 280,095 and taking the remainder tells us how far we are past the **previous** boundary. If we are more than halfway through the frame, it is shorter to count backwards from the **next** one. The result, converted back to ticks, is the signed phase $\phi(S)$:

```math
\phi(S)=\frac{(32S+140047)\bmod280095-140047}{32}
```

The two occurrences of 140,047 shift the remainder into the range −140,047 to +140,047. For the Morag seed, the ordinary remainder is 278,689. We are only $280095-278689=1406$ units **before** the next boundary, so the phase is $-1406/32=-43.9375$ ticks.

![Seed 66,960,167 is 43.9375 ticks before frame boundary 7,650. The enlarged last 80 ticks show it inside the fixed window.](./image/qa/signed-phase-dark.svg#gh-dark-mode-only)
![Seed 66,960,167 is 43.9375 ticks before frame boundary 7,650. The enlarged last 80 ticks show it inside the fixed window.](./image/qa/signed-phase-light.svg#gh-light-mode-only)

[Signed phase calculation](./public/app.js#L770-L773) · [First-encounter settings](./public/app.js#L52-L55)

On the first encounter, the measured center is −40 ticks. We allow 32 ticks on either side:

```math
-72\leq\phi(S)\leq-8
```

```math
\frac{N_{\mathrm{phase}}}{N_{\mathrm{full}}}
 \simeq\frac{65}{8752.96875}\simeq\frac{1}{135}
```

The ratio uses 65 as an approximation. A window contains 65 integer ticks when both endpoints are integers, otherwise 64. In the Morag demo, 4 of the 120 windows contain 65 ticks and the other 116 contain 64. That gives $4\times65+116\times64=7684$ candidates.

**Which frames should we check in the next battle?**

Once we have a reference seed $S_0$, we can use its measured phase instead of −40. Without an external time measurement, we check every frame in the requested interval, allowing ±24 ticks around $S_0+kP$, where $k$ is the number of frames since the reference battle.

With two manual timestamps or two battle-BGM detections, the browser's monotonic clock gives us the elapsed time $\Delta t$ in microseconds. Dividing it by the duration of a frame and rounding to the nearest whole number gives our estimate $\hat{k}$:

```math
\hat{k}=\mathrm{round}\left(\frac{\Delta t\cdot33,513,982}{10^6\cdot560190}\right)
```

![Two readings 30,000,000 microseconds apart span 1,794.783 frames. The nearest whole frame count is 1,795.](./image/qa/frame-estimate-dark.svg#gh-dark-mode-only)
![Two readings 30,000,000 microseconds apart span 1,794.783 frames. The nearest whole frame count is 1,795.](./image/qa/frame-estimate-light.svg#gh-light-mode-only)

[Timestamp difference and frame rounding](./public/app.js#L1333-L1342)

For example, suppose the next encounter starts exactly 30 seconds after the Morag demo. That is about 1,794.783 frames. We try 1,795 frames, plus one frame earlier and one later. For each of these three frame counts, we convert the **whole elapsed interval** to ticks, round once, and add the reference seed:

```math
C_j=S_0+\mathrm{round}\left(\frac{(\hat{k}+j)\cdot280095}{32}\right),
\qquad j\in\{-1,0,1\}
```

```math
\mathcal{S}=\bigcup_{j=-1}^{1}\{C_j-32,\ldots,C_j+32\}
```

```math
|\mathcal{S}|=3(2\cdot32+1)=195
```

![A hypothetical 30-second gap gives three centers: 82,662,993, 82,671,746 and 82,680,499. Each window includes its center and 32 ticks on either side.](./image/qa/predicted-frames-dark.svg#gh-dark-mode-only)
![A hypothetical 30-second gap gives three centers: 82,662,993, 82,671,746 and 82,680,499. Each window includes its center and 32 ticks on either side.](./image/qa/predicted-frames-light.svg#gh-light-mode-only)

[Elapsed time to three seed ranges](./public/app.js#L1328-L1347)

How does that compare with scanning one full second?

```math
\frac{N_{\mathrm{full}}(1\ \mathrm{s})}{|\mathcal{S}|}
=\frac{523655.96875}{195}\simeq2685\approx3000
```

The predicted search checks **195 seeds** whether the configured interval is one or two seconds. If none match, the browser retries the normal phase search. The 195 count covers the first attempt only.

![Fixed and relative phase windows, and the three 65-seed windows predicted by the external timer.](./image/qa/phase-windows-dark.svg#gh-dark-mode-only)
![Fixed and relative phase windows, and the three 65-seed windows predicted by the external timer.](./image/qa/phase-windows-light.svg#gh-light-mode-only)

[Phase windows](./public/app.js#L1465-L1480) · [Reference phase](./public/app.js#L1896-L1900) · [Retry on zero matches](./public/app.js#L1975-L2001)

Phase identification relies on the timing of an actual DS. DeSmuME does not implement these timers correctly for this purpose, so for emulator-generated observations we must brute-force the time interval instead. Some of the hard-coded seeds in the battle branches have offsets of 200–2000 ticks from the frame boundary: a clear signature of emulator-derived samples in this project. For example, the Ragin' Contagion demo seed `0xa467660` has $\phi(S)=+264.46875$, far outside the hardware window. Turn phase filtering off for that demo!

### Why do we use brute force instead of a rainbow table?

What if we calculate all the answers in advance?

![A day of seeds takes 362 GB at eight bytes each, before accounting for different command sequences.](./image/qa/precomputation-dark.svg#gh-dark-mode-only)
![A day of seeds takes 362 GB at eight bytes each, before accounting for different command sequences.](./image/qa/precomputation-light.svg#gh-light-mode-only)

[Timer frequency](./public/app.js#L64-L65) · [Expanding legal commands](https://github.com/DaisukeDaisuke/BattleEmulator/blob/28f5480df78435952970cc95e5d26f42a938caff/BilyoumaSearch.cpp#L297-L312)

A seed alone isn't an answer: the observations depend on which commands the player chooses, whether the hero moves first, how many random values each action consumes, and so on. Even if we stored just eight bytes per seed, one day's worth of timer values would be

```math
523655.96875\cdot86400\cdot8
=361,951,005,600\ \mathrm{bytes}\simeq362\ \mathrm{GB}
```

Before storing a single damage value! Suppose our desktop has 128 GB of RAM and an SSD capable of 6 GB/s sequential reads. We can't fit this table in RAM, and simply reading the whole table from the SSD would take

```math
\frac{362\ \mathrm{GB}}{6\ \mathrm{GB/s}}\simeq60\ \mathrm{s}
```

What about the CPU? At 5 GHz, a battle-emulator turn taking **0.04 μs** costs around 200 clock cycles. Instead of loading a huge table, we generate the random values, execute the battle, and immediately discard the seed if it doesn't reproduce our observations. At that illustrative rate, one second's worth of seeds (assuming one processed turn per seed) costs

```math
523655.96875\cdot0.04\ \mathrm{\mu s}\simeq21\ \mathrm{ms}
```

That looks considerably more attractive than the rainbow table, doesn't it? :)

Of course a time-indexed lookup could read only the relevant slice, rather than the full 362 GB. But a slice of seeds alone tells us nothing we cannot generate by counting, and precomputed answers would need to distinguish the player's action sequences as well. The interesting computation is the battle simulation itself. See the actual throughput of the current implementation in [Benchmark](#benchmark).

### Why do the BruteForcer and Searcher have different RNG implementations?

Actually, they do not even execute the same version of the battle! Take a look at [BattleEmulator.cpp](https://github.com/DaisukeDaisuke/BattleEmulator/blob/bilyouma_new_arugo/BattleEmulator.cpp) rather than just the random number generator.

In the BruteForcer, for each seed we copy the initial players, initialize the RNG cursor to 1 and the battle state to 0, and call `BattleEmulator::Main` with the observed commands and damage array. In matching mode (nonnegative `mode`) we do not construct a `BattleResult`. When the next action or damage disagrees with the observation, we return immediately. We also stop once the observations are exhausted, even in the middle of a turn. We don't care about the remaining battle for this seed.

The Searcher cannot stop in the middle of a turn. Each candidate command leads to a *new state* that becomes the input to the next search expansion. In recording mode (`mode = -1`) the emulator runs the whole turn including camera and end-of-turn processing, records actions, HP, MP, buffs, initiative, charge, etc., and advances the RNG cursor and internal state. Each child receives a copy of the parent's state; the one-turn transition log also supplies the increment to `BattleResult.position` (the optimization cost). There is a third mode (`-2`) for a full simulation without either observation matching or recording.

| | BruteForcer | Searcher |
|---|---|---|
| Seed | Changes for each candidate | Fixed |
| Input | Observed commands/damage | Parent state + candidate command |
| Execution | Stop on first mismatch or end of observation | Complete transition |
| Output | Match/no match | State, recorded events and cost |
| RNG | Generate only as requested | Precompute and reuse the sequence |

![Matching stops at the first mismatch. Search branches reuse the same random values but advance different distances.](./image/qa/rng-access-dark.svg#gh-dark-mode-only)
![Matching stops at the first mismatch. Search branches reuse the same random values but advance different distances.](./image/qa/rng-access-light.svg#gh-light-mode-only)

[Streaming and cached draws](https://github.com/DaisukeDaisuke/BattleEmulator/blob/28f5480df78435952970cc95e5d26f42a938caff/lcg.h#L53-L77) · [Table initialization](https://github.com/DaisukeDaisuke/BattleEmulator/blob/28f5480df78435952970cc95e5d26f42a938caff/lcg.cpp#L30-L63)

Why precompute the RNG only for the Searcher? Because thousands of different branches keep returning to the same positions in the same C table. For seed matching we rarely need enough of any one table to justify constructing it in the first place.

Even in the streaming implementation, we don't have to generate every random value between two requested positions. An LCG step is an affine map

```math
f(x)=ax+c\pmod{2^{64}}
```

```math
f^2(x)=a^2x+c(a+1)\pmod{2^{64}}
```

Composing these maps by repeated squaring advances $n$ steps in $O(\log n)$; the unsigned 64-bit overflow gives us the modular arithmetic for free.

[BruteForceMainLoop](https://github.com/DaisukeDaisuke/BattleEmulator/blob/bilyouma_new_arugo/main.cpp#L873-L899) · [One-turn search transition](https://github.com/DaisukeDaisuke/BattleEmulator/blob/bilyouma_new_arugo/BilyoumaSearch.cpp#L157-L171) · [RNG implementation][lcg-cpp]

### Why does a tiny floating-point error matter?

This is one of the more troublesome parts of reproducing the game.

The old implementation used a fast integer multiplication and shift in place of floating-point random scaling. Let x be the upper 32 bits of the random state. The approximation was

```math
\left\lfloor \frac{x \cdot m}{2^{32}} \right\rfloor
\quad = \quad (x \cdot m) \gg 32
```

The difference between division by 2^32 and 2^32 - 1 is very small. But the result is then converted to an integer, and an arbitrarily small difference at an integer boundary can change that integer by one.

There is another problem: the Japanese game's calculation uses binary32 (single-precision floating point). We must reproduce the floating-point rounding, not merely approximate the division by a real number.

Consider a random choice with m = 2 and a high word of `0x7fffffc0` (2147483584):

| Stage | Result |
|---|---:|
| Old integer scaling | 0 |
| x / (2^32 - 1), before binary32 rounding | 0.499999985215… |
| Rounded binary32 unit | 0.5 |
| Rounded unit × 2, converted to integer | 1 |

![At 0x7fffffc0, binary32 rounding changes the two-way choice from 0 to 1.](./image/qa/binary32-dark.svg#gh-dark-mode-only)
![At 0x7fffffc0, binary32 rounding changes the two-way choice from 0 to 1.](./image/qa/binary32-light.svg#gh-light-mode-only)

[Binary32 conversion](https://github.com/DaisukeDaisuke/BattleEmulator/blob/28f5480df78435952970cc95e5d26f42a938caff/RandomScale.h#L10-L15) · [Two-way threshold](https://github.com/DaisukeDaisuke/BattleEmulator/blob/28f5480df78435952970cc95e5d26f42a938caff/RandomScale.h#L105-L108)

The old approximation places this value on one side of the decision boundary; the actual rounded computation places it on the other.

One incorrect branch can invalidate the rest of a battle. If the two enemy actions consume different numbers of random values, even the subsequent RNG position can become wrong.

The current [RandomScale.h][random-scale] in the Ragin' Contagion branch contains a more elaborate implementation. Among other things, it:

- Reconstructs the binary32 spacing from the high word of the LCG output.
- Reconstructs rounding using integer operations and saturates the result to the expected range.
- Computes decision thresholds at compile time for common random ranges.
- Prevents fusion of floating-point operations where an intermediate rounding is required.

For example, the 2-way choice reduces to a comparison against a compile-time threshold. The 100-way case uses 99 precomputed boundaries. This is much more interesting than simply replacing division with a bit shift: precision and speed are being optimized together.

### If the game already displays damage, why does brute force simulate the battle from the beginning?

The damage value is the *result* of the computation, not the input to the random number generator.

Suppose the first observation is an enemy's damage of 23. Before the game gets to the damage calculation, it may already have rolled for action selection, initiative, evasion, critical hits and camera processing. The next action depends on the result of all the previous actions, including whether someone died, whether an effect was applied, and how far we moved through the C table.

We therefore start with the actual initial state and test each observation as it happens. The first wrong action or damage eliminates the candidate; we don't have to wait until the end of the battle.

Here is a particularly interesting example from Gernick (ゲルニック将軍). Suppose Multithrust deals 46 damage to an armored enemy and 122 to Gernick. The number displayed by the game is

```math
\frac{46+122}{2}=84
```

The emulator needs to compare 84 against the observation, while subtracting **46 and 122** from the two enemies' individual HP. Subtracting 84 from both would give us the correct display and the wrong battle!

![Multithrust subtracts 46 and 122 HP from separate targets but displays their average, 84.](./image/qa/multithrust-dark.svg#gh-dark-mode-only)
![Multithrust subtracts 46 and 122 HP from separate targets but displays their average, 84.](./image/qa/multithrust-light.svg#gh-light-mode-only)

[Damage per target](https://github.com/DaisukeDaisuke/BattleEmulator/blob/25f8beb39a2901dcfef3e9b35833141756788ae9/BattleEmulator.cpp#L2329-L2360) · [Displayed average and HP updates](https://github.com/DaisukeDaisuke/BattleEmulator/blob/25f8beb39a2901dcfef3e9b35833141756788ae9/BattleEmulator.cpp#L1222-L1244)

### Why does the optimizer keep changing the hero's equipment?

Because equipping a weapon is also a way of manipulating the RNG!

In the Lv8 Wight Knight battle, the hero has 57 attack with a sword and 28 without it. Even when defending, the game performs a damage calculation against the hero's own defense. Removing the sword can make that computation consume one fewer random number. We can equip it again on the next turn, but the random number position is now different.

![Defending without the sword can leave the RNG cursor one draw behind the equipped case.](./image/qa/equipment-dark.svg#gh-dark-mode-only)
![Defending without the sword can leave the RNG cursor one draw behind the equipped case.](./image/qa/equipment-light.svg#gh-light-mode-only)

[Lv8 attack values](https://github.com/DaisukeDaisuke/BattleEmulator/blob/a3801c2914257a86c763a1875c6eb4a116791c8b/BattleEmulator.h#L30-L39) · [Defend rolls](https://github.com/DaisukeDaisuke/BattleEmulator/blob/a3801c2914257a86c763a1875c6eb4a116791c8b/BattleEmulator.cpp#L1080-L1102) · [Weapon choices][knight-search]

Later battles take this much further. **We consider the weapon and the action together on every turn**, not just when defending. In the Erugiosu searcher we enumerate legal commands with the available equipment states (including bare hands and the Ganann weapon). The battle emulator changes equipment before executing the turn and recalculates the relevant attack/buff state. In Ganasadai's second form we can likewise try a spell, building tension, or other preparation with or without the spear, then equip it again when we need Multithrust.

Erugiosu is a particularly ridiculous example! The optimizer tries to push him into **action table C (`TYPE_2C`)** as quickly as possible. This is the enemy's action table containing Mera Zoma (Kafrizz), not the random number table. Once there, we maintain Magic Mirror and use equipment changes as an instantaneous RNG adjustment to make him cast Mera Zoma into his own reflection as often as possible. This can generate roughly 300 damage per turn from reflected spells alone and defeat him in 15 or so turns. Instead of attacking the final boss ourselves, we are optimizing how efficiently he can attack himself! :)

[Action table C](https://github.com/DaisukeDaisuke/BattleEmulator/blob/erugiosu_new_arugo/BattleEmulator.cpp#L336-L376) · [Magic Mirror reflection](https://github.com/DaisukeDaisuke/BattleEmulator/blob/erugiosu_new_arugo/BattleEmulator.cpp#L1428-L1450) · [Search evaluation for Magic Mirror](https://github.com/DaisukeDaisuke/BattleEmulator/blob/erugiosu_new_arugo/ErugiosuSearch.cpp#L161-L165)

If $A(s)$ is the set of available commands and $E(s)$ the set of available equipment configurations, the searcher's branching factor includes

```math
\sum_{e\in E(s)} |A(s,e)|
```

Not simply $|A(s)|$. The hero's damage may be the same this turn, but a single different RNG consumption can completely change the next five turns. This is why we search equipment changes, rather than hard-code a rule such as "always equip the strongest weapon."

[Erugiosu equipment/action expansion](https://github.com/DaisukeDaisuke/BattleEmulator/blob/erugiosu_new_arugo/ErugiosuSearch.cpp#L330-L356) · [Ganasadai's second form](https://github.com/DaisukeDaisuke/BattleEmulator/blob/ganasadai2_new_arugo/Ganasadai2Search.cpp#L407-L429)

### How does video recognition work?

We have gone through three generations of video recognition:

* **v1 (C# / CPU):** We used Emgu CV and brute-force image template matching on video captured via OBS. It has been completely abandoned; the source is still available [here](https://github.com/DaisukeDaisuke/dq9RTAVideoRecognitions.csharp).
* **v2 (WebGPU):** We ported the C# template matcher to WebGPU. Moving the comparisons to the GPU was great for computation, but didn't solve the other problem: every additional boss required an enormous amount of work preparing and testing image templates. After implementing only five bosses, development stalled.
* **v3 (OCR):** GPT-6.3-astra came up with a brilliant idea! **Instead of trying to recognize what the game is doing by matching pictures, why not simply read what the game is telling us?**

And, rather amusingly, our text OCR can run at up to **12 frames per second on the CPU**, without WebGPU or a neural-network OCR model. How on earth is reading Japanese text cheaper than matching images?

**We are not trying to read arbitrary Japanese text. We are reading DQIX!**

The battle messages use a known 12-pixel font, appear on two lines in a predictable part of the screen, and contain a surprisingly small set of phrases.

![The reader crops the two message lines from OBS, checks actions and numbers separately, and sends confirmed events to seed matching.](./image/qa/video-input-dark.svg#gh-dark-mode-only)
![The reader crops the two message lines from OBS, checks actions and numbers separately, and sends confirmed events to seed matching.](./image/qa/video-input-light.svg#gh-light-mode-only)

[Capture size](./public/vision.js#L39-L40) · [Message crop](./public/vision_new.js#L127-L130) · [Grid sampling](./public/vision_new.js#L298-L319) · [Frame processing](./public/vision.js#L1249-L1268)

#### How do we recognize the characters?

The video comes from OBS Virtual Camera. The reader extracts an 864 × 136 pixel rectangle containing the two battle message lines. In the normal recognition path it samples two grids of 217 × 13 points at approximately 3.75 capture pixels per DS pixel.

The screenshot may have been slightly shifted or scaled in OBS. Instead of searching the entire image for every phrase, we use the periodic structure of the text's edges to estimate the original DS pixel grid. The code tests candidate pixel pitches by accumulating the edge strength at their corresponding spatial frequencies and uses glyph quality to resolve the remaining alignment error.

The battle background also changes brightness during actions. We estimate the local background-to-foreground contrast, distinguish the glyphs from their shadows, and use different thresholds for bright and dim scenes.

Now suppose a character is represented by a 12 × 12 binary mask $B$. Rather than storing and comparing all 144 individual pixels, we divide it into 2 × 2 blocks and count the foreground pixels in each block:

```math
g_{u,v}=\sum_{i=0}^{1}\sum_{j=0}^{1}B_{2u+i,2v+j},
\qquad 0\leq u,v<6
```

We have reduced the character to just **36 numbers, each between 0 and 4**. A little compression noise that moves a stroke within a block does not even change the feature!

![A 12 by 12 example glyph becomes 36 ink counts. The outlined two-by-two block contains three ink pixels.](./image/qa/glyph-features-dark.svg#gh-dark-mode-only)
![A 12 by 12 example glyph becomes 36 ink counts. The outlined two-by-two block contains three ink pixels.](./image/qa/glyph-features-light.svg#gh-light-mode-only)

[Block counts](./public/vision_new.js#L14-L22)

**Which character fits one window?**

The classifier compares the 36 counts in the window ($g$) with the counts for each allowed character ($r$). It adds up the absolute differences, so extra ink in one block cannot cancel missing ink in another:

```math
d(g,r)=\sum_{k=0}^{35}|g_k-r_k|
```

Consider a synthetic sample with 28 ink pixels. The dictionary entry for `６` also has 28, but one block has an extra pixel and another has one too few. Its distance is $1+1=2$. The entry for `８` has 29 pixels, yet only one block differs. Its distance is 1, so `８` wins.

![The sample differs from the dictionary entry for 6 in two blocks and from 8 in just one.](./image/qa/glyph-distance-dark.svg#gh-dark-mode-only)
![The sample differs from the dictionary entry for 6 in two blocks and from 8 in just one.](./image/qa/glyph-distance-light.svg#gh-light-mode-only)

[Dictionary entries for 6 and 8](./public/vision_new.js#L858-L860) · [Nearest match](./public/vision_new.js#L40-L54)

Total ink still helps us skip work. If the best distance so far is 2, a 31-pixel entry cannot beat it: at least three pixels differ from the 28-pixel sample. The classifier also stops adding block differences as soon as the running total reaches the best distance.

**Where does the next character start?**

A 12-pixel window can start at any column. Shifting it by just one pixel changes which strokes fall into each block. The decoder works from right to left, storing the best score $F(x)$ for the rest of the line starting at column $x$. At each column it can skip one pixel or accept a valid glyph and advance 12 pixels. A glyph with $n_x$ ink pixels and distance $d_x$ contributes $n_x-1.5d_x$ points:

```math
F(x)=\max\left(F(x+1),\ n_x-1.5d_x+F(x+12)\right)
```

In the 24-column example below, the `８` at column 1 scores $28-1.5\times1=26.5$. It occupies columns 1 through 12, so it overlaps the `８` starting at column 12. Taking the slightly weaker `６` at column 0 instead scores $28-1.5\times2=25$ and leaves the second `８` intact. The best pair scores **51.5**.

![Two 8s would share column 12. Reading a 6 at column 0 and an 8 at column 12 instead gives 51.5 points.](./image/qa/glyph-windows-dark.svg#gh-dark-mode-only)
![Two 8s would share column 12. Reading a 6 at column 0 and an 8 at column 12 instead gives 51.5 points.](./image/qa/glyph-windows-light.svg#gh-light-mode-only)

[Window checks and scoring](./public/vision_new.js#L500-L513) · [Reading the chosen windows](./public/vision_new.js#L514-L533)

<details>
<summary>Reproduce both examples with the line decoder</summary>

Each integer below encodes one column of 12 pixels. Run this in the browser console with [vision_new.js](./public/vision_new.js) loaded. This exercises the general text decoder; damage values have additional checks described below.

```js
const dict = new VisionNew.BattleSet(VisionNew.battle);
const cols = Uint16Array.of(
  0, 0, 0, 988, 0, 3123, 0, 3123, 0, 2005, 16, 0,
  0, 0, 988, 0, 3123, 0, 3123, 0, 2005, 16, 0, 0
);
for (const digit of ['６', '８']) {
  console.log(digit, dict.nearest(cols, 1, 28, [dict.idx.get(digit)]).dist);
}
// ６ 2, ８ 1
console.log(VisionNew.decode(dict, cols, {}).text); // ６８
```

</details>

#### Rebuilding the HP/MP features

The lower-screen status panel uses bold 6×8 digits, not the 12×12 message font. [tools/build-vision-status.cjs](./tools/build-vision-status.cjs) samples labelled captures with FFmpeg and uses the same `signature` function as the reader. It does not use the existing OCR results to assign labels. Only the 2×2 block counts are published.

Create a private `samples.json` next to your captures. This example covers all ten digits and both labels; replace the filenames, times in seconds and transcribed values with your own:

```json
[
  {"file":"hp.png", "hp":46, "mp":15},
  {"file":"battle.mp4", "time":5,  "dy":-2, "hp":301, "mp":161},
  {"file":"battle.mp4", "time":27, "dy":-2, "hp":298, "mp":157}
]
```

Use a native 256×192 lower screen or a stacked 256×384 screenshot. For OBS video, `time` selects a frame with the lower screen at (960, 0), size 960×720. For an OBS still, set `"obs":true`. Optional `dx`/`dy` shift the sampling grid in capture pixels (default 0). Keep the original media outside the repository.

```sh
node tools/build-vision-status.cjs /path/to/samples.json          # print available features
node tools/build-vision-status.cjs /path/to/samples.json --write  # update public/vision_new.js
```

For repeated samples the most frequent signature wins. Resolve ties by adding clear samples. `--write` requires all 12 entries and rejects empty or ambiguous signatures before modifying either dictionary.

#### Why don't we just parse the OCR text and send it to the battle emulator?

Because reading a single digit incorrectly would ruin the seed identification! The damage reader first finds the literal Japanese suffix `のダメージ` in the original pixel features. It then reads the preceding digits, compares the best and second-best candidates, rechecks ambiguous strokes with alternative contrast settings, and distinguishes `合計` (total) from `平均` (average). Healing amounts that appear above the hero have their own small digit reader.

Both the action recognizer and the numeric tracker wait for agreement across successive video frames. At the maximum inspection rate,

```math
\Delta t=\frac{1000}{12}\simeq83.3\ \mathrm{ms}
```

so we can obtain a second reading about 83 ms later. Repeated frames and repeated messages are handled by the battle history tracker rather than counted as additional attacks.

![The readings 34, 84, 84, 84 confirm a single damage event of 84.](./image/qa/damage-tracking-dark.svg#gh-dark-mode-only)
![The readings 34, 84, 84, 84 confirm a single damage event of 84.](./image/qa/damage-tracking-light.svg#gh-light-mode-only)

[Inspection rate](./public/vision.js#L512-L516) · [Reading confirmation](./public/vision_new.js#L590-L602) · [Applying damage once](./public/vision.js#L988-L1022)

Adding another boss now mostly means describing its text phrases, the corresponding action IDs, and any special battle rules, rather than collecting a new image for every action and every variant of the message. The shared character dictionary does the recognition work. The boss name and the entrance message even let us select the appropriate emulator automatically!

The recognized commands, targets and damage values are assembled into the observation history and sent straight to the BruteForcer. This is also how an observed result distinguishes the camera branches discussed in [Known Issues](#known-issues).

See [vision_new.js](./public/vision_new.js) for the glyph classifier, OCR, damage recognition and boss rules, and [vision.js](./public/vision.js) for OBS input, the 12fps scheduling, history tracking and the connection to the battle emulator.

## Optimization Algorithms

### Does the search algorithm always return an optimal solution?

No! Once the seed is known, we have a **combinatorial optimization problem with the future already known**. It sounds easy until we count how many futures there are.

Suppose we have only ten legal choices on each turn. After 15 turns, the number of possible complete action sequences is

```math
10^{15}=1,000,000,000,000,000
```

Even at ten million simulated transitions per second (an extremely good search implementation!), the time needed just to visit that many leaves is

```math
\frac{10^{15}}{10^7}=100,000,000\ \mathrm{s}\simeq3.17\ \mathrm{years}
```

And in 1.5 seconds we can execute only 15 million transitions. Equipment changes multiply the choices further, and there are battles with more than 15 turns. We need something a little cleverer than a faster CPU!

Most of our tactical searchers minimize `BattleResult.position`, the number of recorded action events. The exact optimization objective depends on the battle.

If both the hero and a two-action enemy normally act, defeating the enemy with the hero's first action on the last of $d$ turns costs only

```math
3(d-1)+1
```

rather than $3d$. The player also has to navigate equipment and command menus, so several searchers compare equipment changes and cursor movements as secondary costs. For the first form of Ganasadai, a valid winning route must also end with at least 200 HP and 6 MP: killing him with 199 HP is not a solution.

We use **GPT-6.3-astra to write a dedicated solver for each battle branch.** It is not one generic beam search that we keep hoping will work for every boss. The objective is to return a solution within the time available during a real run; in practice these solvers often find the optimum, even though their time-bounded search does not in general guarantee it.

Here are a few of the tricks in the current implementations:

| Battle | What the solver actually does |
|---|---|
| [Wight Knight LV6/7](https://github.com/DaisukeDaisuke/BattleEmulator/blob/reokonn_lv8_new_arugo/ReokonnLv6Search.cpp) | Layered search preserving a Pareto frontier of healing items, MP and HP rather than merging states just because their RNG positions agree. |
| [Wight Knight LV8](https://github.com/DaisukeDaisuke/BattleEmulator/blob/reokonn_lv8_new_arugo/ReokonnSearch.cpp) | Groups candidates by RNG position, compares resources, critical-hit opportunities and equipment changes, and reopens short segments of its winning route for improvement. |
| [Ragin' Contagion][panderm-search] | Starts with a beam of width 32; increases width fourfold, uses a complementary damage-first search, and repairs the end of the best winner. It preserves paths with different charge, Acrobat Star and status durations even if their immediate damage is poor. |
| [Goreon][goreon-search] | Finds an upper bound quickly, then uses optimistic remaining damage and action counts for branch-and-bound. |
| [Ganasadai II](https://github.com/DaisukeDaisuke/BattleEmulator/blob/ganasadai2_new_arugo/Ganasadai2Search.cpp) | Alternates between grouping by RNG position and enemy rotation and merging genuinely identical states; searches both equipment choices and attack preparation. |
| [Lleviathan rematch](https://github.com/DaisukeDaisuke/BattleEmulator/blob/nusisama2_new_arugo/NusisamaSearch.cpp) | Divides the beam between ten combinations of five tension levels and attack buffs, so an important healing or setup turn isn't discarded by a damage-only ranking. |

The interesting part isn't what the algorithms are called. It is how we prevent an apparently weak state from being thrown away before it turns into a decisive critical hit! Every accepted tactical winner is replayed from the original seed and the original battle state. This gives us a usable route, rather than a prediction based on the internal score of a search node.

See the [fresh tactical measurements](#benchmark) for what these solvers actually accomplish.

## Known Issues

### Why can even a perfect battle emulator fail to predict the next turn?

There is a slightly ridiculous problem specific to the DQIX battle emulator. **Even if we reproduce the battle system, the random number generator, and the camera algorithms perfectly, we cannot solve it by simulation alone!**

Why? DQIX effectively uses an uninitialized stack field as an additional random input to its camera system. The stack area is reused by all sorts of unrelated functions, including the text renderer. Its contents depend on what the game has been doing, not on the initial battle seed.

**The technical details**

The function at `021E1958` constructs a 12-byte actor row, but it initializes only the following fields:

| Offset | Contents |
|---|---|
| `row+0` | Actor ID |
| `row+1` | Presentation class |
| `row+4` | **Uninitialized!** |
| `row+8` | Pointer to the presentation object |

The routines at `021E05F0` and `021E08BC` reuse exactly the same stack area, at caller SP − 0xB4. The routine at `021E2904` explicitly writes 1 into some rows, but other values are left over from unrelated operations.

Here is one set of values actually observed in the stack:

```text
[0x02392920, 0x02392920, 8, 15]
```

Each value comes from `row+4` in a **different** actor row. The HUD text renderer (`0204F284 → 0204F2F8`) left two saved registers containing a renderer context pointer, a glyph width of 8 and a four-bit drawing value of 15 in those stack slots.

![The 12-byte row builder leaves bytes 4 through 7 untouched. In four successive rows, two saved pointers, 8 and 15 all test as nonzero.](./image/qa/camera-stack-dark.svg#gh-dark-mode-only)
![The 12-byte row builder leaves bytes 4 through 7 untouched. In four successive rows, two saved pointers, 8 and 15 all test as nonzero.](./image/qa/camera-stack-light.svg#gh-light-mode-only)

[Actor row layout and HUD trace](https://github.com/DaisukeDaisuke/BattleEmulator/blob/0cdb94e353ec620ecc3b64a496a735ff792f5451/camera/requested.md?plain=1#L1-L8) · [Renderer stack overlap](https://github.com/DaisukeDaisuke/BattleEmulator/blob/0cdb94e353ec620ecc3b64a496a735ff792f5451/camera/freecam_fast_runtime.hpp#L856-L900)

But the camera reads these leftover bytes anyway. When `021E2664` encounters a nonzero `row+4`, it bypasses the normal early-return condition and attempts to move the actor to a less crowded position on the 9×9 presentation grid. This changes the subsequent camera processing and can change how many random numbers are consumed.

In the example below, the actor starts at node 40 with its goal also set to 40. Nodes 30 and 31 are blocked. With four of six neighbors free and no conflict, a zero `row+4` lets the function return immediately. Change only that field to a nonzero value and the function selects node 39 instead.

![With the same four free neighbors, a zero field keeps goal 40 while a nonzero field selects goal 39.](./image/qa/camera-goals-dark.svg#gh-dark-mode-only)
![With the same four free neighbors, a zero field keeps goal 40 while a nonzero field selects goal 39.](./image/qa/camera-goals-light.svg#gh-light-mode-only)

[Grid and neighbor order](https://github.com/DaisukeDaisuke/BattleEmulator/blob/0cdb94e353ec620ecc3b64a496a735ff792f5451/camera/freecam_route.hpp#L24-L74) · [Fallback goal selection](https://github.com/DaisukeDaisuke/BattleEmulator/blob/0cdb94e353ec620ecc3b64a496a735ff792f5451/camera/freecam_setup.hpp#L578-L623)

So let's use the actual game as part of the computation. At every unresolved camera decision, the emulator evaluates the alternative camera histories. We then observe the next enemy actions, the action order, or the damage values on the real DS. If the prediction from one history disagrees with what happened on the screen, we discard that history.

For example, in the Gernick benchmark at seed 95000000, the Searcher actually returned Zaki against guard B as a common command, with the following two predicted results:

| After executing the common command | Predicted remaining hero HP |
|---|---:|
| Observation 1 | 216 |
| Observation 2 | 298 |

![Gernick: cast Zaki on guard B, then use the observed 216 or 298 HP to narrow the camera histories.](./image/qa/camera-branches-dark.svg#gh-dark-mode-only)
![Gernick: cast Zaki on guard B, then use the observed 216 or 298 HP to narrow the camera histories.](./image/qa/camera-branches-light.svg#gh-light-mode-only)

[Common command checks](https://github.com/DaisukeDaisuke/BattleEmulator/blob/25f8beb39a2901dcfef3e9b35833141756788ae9/GerunikkuSearch.cpp#L594-L618) · [Grouping visible results](https://github.com/DaisukeDaisuke/BattleEmulator/blob/25f8beb39a2901dcfef3e9b35833141756788ae9/main.cpp#L374-L418) · [Benchmark conditions](#benchmark)

We don't have to read the game's stack or even know where the camera pointed. Just execute the common command and measure what happened in the battle! The observed actions and damage distinguish the two outcomes, and we can resume the search with the corresponding history.

This is why the camera-aware battle emulators are **observation-driven implementations**. The BruteForcer itself already supports identifying camera branches while identifying the seed:

- Execute the combat portion of the turn once, rejecting mismatches before doing expensive camera work.
- Branch only when the camera actually reads an unresolved `row+4`; evaluate the possible participant rows and their zero/nonzero values from the saved pre-camera state.
- Retain the states that reproduce the observed battle. Merge only equivalent states, and count multiple matching camera histories for the same seed as one seed.

The Gernick Searcher looks ahead along the first compatible history, `[1]`, and selects a common command that is legal and survivable across the remaining histories. When the visible results diverge, the user selects the result that actually happened, and the Searcher plans again. Killer Armour goes even further: it uses AND/OR search to construct a winning strategy across every modeled observation branch, rather than just a single winning sequence.

The solution to an unpredictable camera system was not to predict the stack more accurately. **It was to turn the battle itself into a measurement of the hidden state!**

[Camera reverse engineering notes](https://github.com/DaisukeDaisuke/BattleEmulator/blob/gerunikku1_new_arugo/camera/requested.md) · [Gernick search][gernick-search] · [Killer Armour AND/OR search][kira-search]

### Why has a four-character party emulator not been developed?

* Unlike enemy AI, which can often be quantized into small rotation tables and discrete random choices, the AI that selects the other party members' actions is very difficult to reduce to a compact set of rules. It is implemented as one enormous function! We have to reproduce its decisions as well as their effects on the C table.
* During ally healing, certain abilities, and coordinated attacks, the game's choice between a fixed and a free camera is, as explained above, **illogical** from the perspective of the battle simulator. It depends on hidden presentation state rather than just the battle rules and the known RNG sequence. Reproducing it means understanding a substantial part of the battle presentation system, not merely its damage formulas.
* We must now consider the commands, targets, action order, AI decisions, and camera histories of an entire party instead of just one hero. This is a much larger combinatorial problem.

But we now have something that we didn't have before: **we have reduced the initial seed search to roughly 1/3000 of its original size using the external timer on actual hardware!** And we have already developed a way of resolving unknown camera histories from observations, rather than requiring that the entire game be perfectly predictable.

We can spend considerably more computation on reconstructing and distinguishing the remaining battle states. The four-character party emulator is no longer such a distant goal. I expect we will achieve it in the near future!

### Other limitations

- The キラーアーマー implementation uses observational approximations for reinforcement placement and weapon-dependent approach distances.
- The Metal Slime configuration models a one-on-one fight. The hero's escape command models the failed escape that continues the battle.
- Phase filtering is for real hardware; use an unfiltered search for DeSmuME observations.
- A search that reaches its time, expansion or depth limit without finding a win has not necessarily proved defeat.
- Battle branches are snapshots of different stages of development. There is no automatic mechanism that ports every numerical correction or search improvement to all branches.

## Benchmark

### How fast are the current BruteForcer and Searcher?

Let's actually run them! The current deployment contains 34 WASM modules. On December 30, 2026, we executed the **published build `52686110500-1`** from the [GitHub Actions deployment](https://github.com/DaisukeDaisuke/BattleEmulator/actions/runs/52686110500) rather than copying the benchmark figures from an earlier version of the C++ solver.

- Intel Xeon Platinum 8573C cloud CPU, Linux, Node.js v24.24.0 (V8); single execution thread. The actual Emscripten-generated modules are loaded using the same `Module` interface as the Web Worker, with a Worker environment shim. No C++ source or WASM instructions are changed.
- **BruteForcer:** one million candidates in `[94000000, 95000000)`, phase filtering disabled, one warm-up + median of five runs of `wasm_bruteforce_range`. Inputs in the table are synthetic short damage observations, not full battle recordings; they need not have a matching seed in this interval.
- **Searcher:** `wasm_search_dump(0, seed, 1, 0)` with seeds `95000000`, `95000001`, `95000002` in that order, no fixed actions (empty input or `-- ` for grouped-input parsers), each executed once. The solver's own budget is used. The median latency and median per-call processed-turn rate are shown. The two explicitly marked exceptions require an observed prefix.
- Both timings exclude input parsing and WASM initialization. Search timing includes the solver's replay and production of its output. A processed turn is not a unique seed or a unique search node.

Look at the Wight Knight Lv8 and Lleviathan rematch. These are **fresh search results**, not the speed of the inner battle-simulation loop:

| Solver | Seed (decimal) | First victory | Final search | Processed turns | Verified position |
|---|---:|---:|---:|---:|---:|
| Wight Knight Lv8 | 95000000 | 39.6 ms | 1477.6 ms | 4,353,032 | 40 |
| Wight Knight Lv8 | 95000001 | 22.1 ms | 1470.9 ms | 4,321,767 | 34 |
| Wight Knight Lv8 | 95000002 | 34.4 ms | 1470.3 ms | 3,622,941 | 42 |
| Lleviathan rematch | 95000000 | 12.0 ms | 1027.6 ms | 1,188,126 | 43 |
| Lleviathan rematch | 95000001 | 6.1 ms | 997.2 ms | 1,416,632 | 40 |
| Lleviathan rematch | 95000002 | 6.3 ms | 992.6 ms | 1,556,956 | 40 |

In the rematch we already had a winning route after **6.1 ms** for the second seed, but spent the rest of the budget looking for better routes. In Goreon all three runs returned a route of position 13 and reported `optimal=yes`; the median search took just **6.13 ms**! Conversely, the Lv6 and Lv7 Wight Knight configurations did not find a winner for these three seeds within their budgets. This is a much more interesting benchmark than measuring an emulator's turn rate in isolation.

The fastest million-seed scan in this run was the Lv4 shield Burudoga configuration (73.1 ms, 13.67 million processed turns/s, roughly 0.073 μs per processed turn). Why is the Searcher sometimes an order of magnitude slower per simulated turn? It has to finish each transition and maintain the search states, queues, candidate selection, costs, and replay verification, while the BruteForcer usually stops a candidate at its first wrong observation. The two numbers measure different jobs.

<details>
<summary>All 34 configurations — actual WASM execution</summary>

| Configuration | Scan input | 1M seeds (ms) | Scan (M turns/s) | Search median (ms) | Search (M turns/s) | Positions in seed order |
|---|---|---:|---:|---:|---:|---|
| `slime` | `1-25-33` | 1222.3 | 0.82 | — | — | Seed matching only |
| `burudoga_lv2_tate_soldier` | `1-25-33` | 94.0 | 10.64 | 390.3 | 0.25 | 25 / 23 / 23 |
| `burudoga_lv2_tate_soldier_no_seisui` | `1-25-33` | 79.7 | 12.55 | 152.8 | 0.51 | 28 / 25 / 23 |
| `burudoga_v9_tate` | `1-25-33` | 73.1 | 13.67 | 236.4 | 0.23 | 19 / 17 / 17 |
| `burudoga_v9_no_tate` | `1-25-33` | 83.4 | 11.98 | 235.1 | 0.23 | 19 / 17 / 17 |
| `reo_lv6` | `a33` | 162.8 | 6.14 | 1472.2 | 2.40 | 0/3 wins |
| `reo_lv7` | `a33` | 155.8 | 6.42 | 1473.1 | 2.14 | 0/3 wins |
| `reokonn_v6` | `a33` | 122.5 | 8.16 | 1470.9 | 2.94 | 40 / 34 / 42 |
| `isilyudaru_v6` | `a33` | 144.5 | 7.45 | 1471.8 | 2.44 | 43 / 43 / 46 |
| `metaru` | `a33` | 254.6 | 3.93 | 0.22 | 0.01 | 2 turns‡ |
| `bilyouma_v6` | `a33` | 184.4 | 5.42 | 1476.2 | 1.28 | 3 routes† |
| `zilyadama_v6_tamahane` | `a33` | 103.2 | 9.69 | 1478.1 | 1.84 | 3 routes† |
| `zilyadama_v6_hagane` | `a33` | 214.6 | 4.66 | 1475.3 | 2.66 | 3 routes† |
| `nusisama1_v6_tamahane` | `a33` | 124.7 | 8.02 | 1491.7 | 3.10 | 41 / 40 / 39 |
| `nusisama1_v6_hagane` | `a33` | 123.3 | 8.11 | 1491.8 | 2.95 | 51 / 45 / 46 |
| `isinobannninn_v6` | `a33` | 200.7 | 4.98 | 149.3 | 2.36 | 3 routes† |
| `zuo_v6` | `a33` | 185.2 | 5.53 | 87.7 | 1.58 | 19 / 22 / 19 |
| `anonn_v6` | `a33` | 235.4 | 4.31 | 53.7 | 0.74 | 3 routes† |
| `silyarumana_v6` | `a33` | 269.3 | 3.74 | 553.3 | 2.13 | 3 routes† |
| `erusionn_v6` | `a33` | 367.7 | 2.72 | 144.1 | 0.76 | 28 / 28 / 28 |
| `gadonngo_v6` | `a33` | 277.8 | 3.60 | 9.98 | 0.65 | 13 / 13 / 13 |
| `gureinaru_v6` | `a33` | 198.2 | 5.05 | 143.8 | 0.76 | 3 routes† |
| `goreonn_v6` | `a33` | 213.7 | 4.68 | 6.13 | 1.65 | 13 / 13 / 13 |
| `gerunikku1_gouketu` | `1-25-33` | 1067.1 | 0.94 | 203.8 | 0.15 | 3 common moves |
| `gilyumei1_v6` | `1-25-33` | 244.0 | 4.10 | 226.9 | 1.76 | 22 / 22 / 22 |
| `gilyumei2_v6` | `1-25-33` | 205.1 | 4.87 | 194.1 | 1.57 | 16 / 16 / 13 |
| `ganasadai1_gouketu` | `1-25-33` | 191.8 | 5.21 | 151.3 | 1.47 | 18 / 21 / 18 |
| `ganasadai2_gouketu` | `1-25-33` | 296.3 | 3.38 | 1403.0 | 0.76 | 22 / 22 / 25 |
| `kira_ama` | `1-25-33` | 501.2 | 2.00 | 4.21 | 0.06 | 4 turns‡ |
| `erugiosu_1_gouketu` | `1-25-33` | 189.4 | 5.28 | 404.1 | 1.81 | 22 / 22 / 22 |
| `baruborosu_gouketu` | `1-25-33` | 223.1 | 4.48 | 548.1 | 1.29 | 31 / 33 / 29 |
| `erugiosu_gouketu` | `1-25-33` | 200.3 | 4.99 | 1484.9 | 2.10 | 31 / 31 / 32 |
| `erugiosu_super` | `1-25-33` | 197.9 | 5.05 | 592.7 | 0.75 | 33 / 36 / 37 |
| `nusisama2_v6` | `1-25-33` | 151.9 | 6.58 | 997.2 | 1.42 | 43 / 40 / 40 |

† The solver returned a route but its public dump did not print a numeric final `BattleResult.position`. The Gernick rows stop at a common command with multiple distinct visible results; they are not three complete single-route wins. "0/3 wins" is a result of the timed search, not a proof of defeat.

‡ **Killer Armour and Metal Slime:** three timings of a single matched prefix rather than three empty-prefix seeds. For Killer Armour, seed `0x5cc1a6d`, input `197-25-94-A`, a route finishing on turn 4 was returned on every run. For Metal Slime, seed `0x029adb04`, input `197-196-8 2-`, one additional Metal Slash completed the battle on turn 2 on every run. In both cases the seed was checked with `wasm_bruteforce_range(0, seed, seed+1)` before tactical search. The elapsed times of these tiny searches include the exported function call and table generation, so the turn/sec values are not representative of sustained inner-loop throughput.

</details>

This is a sample of actual solver behavior, not a proof of globally optimal routes for every seed. The useful result is the verified position we can achieve within the player's waiting time, as well as how many transitions we can execute.

## Architecture

### Why one boss per branch?

Many parts of the battle system can be shared, but enemy AI, action availability, initial stats, observability, and optimization objectives differ between battles.

A fully generalized battle engine would require making these differences configurable. That could be useful, but it would be a substantially larger engineering project than reproducing a particular fight.

Keeping one battle implementation per branch makes it possible to specialize many values at compile time and to change the optimizer without affecting unrelated battles. The downside is the synchronization cost: fixing an error in one branch does not automatically fix it in the other 24.

The `Frontend` branch provides the shared browser interface instead of carrying all of the battle-specific rules.

```mermaid
flowchart LR
    A[Player input] --> C[Browser controller]
    B[Optional video recognition] --> C
    C --> D[Web Worker 1]
    C --> E[Web Worker 2]
    C --> F[Web Worker N]
    D --> G[WASM seed matching]
    E --> G
    F --> G
    G --> H[Matching seed and observations]
    H --> I[Battle-specific tactical search]
    I --> J[Replayed strategy]
    J --> C
```

- [app.js](./public/app.js): timing, candidate windows, scheduling and results
- [worker.js](./public/worker.js): Web Worker execution of the selected WASM module
- [vision.js](./public/vision.js) / [vision_new.js](./public/vision_new.js): camera-based observations
- [GitHub Actions](./.github/workflows/webassembly.yml): C++ builds and deployment

A public name such as `bilyouma_v6` identifies the web configuration. The algorithms live in the corresponding battle branch.

### Why not use machine learning?

If a full battle state and its RNG position are available, we can execute a candidate command and calculate its outcome. The problem is finding the action sequence in a very large search space, not learning an unknown damage distribution from examples.

Machine learning could potentially provide a useful search heuristic. But it is not necessary to run a search, and a learned evaluation alone would not prove either battle correctness or optimality.

An important property of the emulator is that a proposed solution can be replayed. The same verification is necessary regardless of how the sequence was discovered.

### Why C++ instead of Rust or C?

Because C++ is the language the original developer knows best.

It also provides the low-level control, compile-time evaluation and efficient memory layouts needed for the battle simulation and search. We can specialize the battle implementation and compile it to WebAssembly without having to implement the emulator again in JavaScript.

### Why not read memory from the running game?

The point of the project is to reconstruct the relevant state from the information available during a run, not to read hidden game state directly. The applicable RTA rules determine what assistance is permitted. See the linked CTable regulations below.

## Contribution

The most useful bug report is not simply that the prediction was wrong. It is **the first action at which the prediction and the hardware disagree.**

Please include the battle and configuration, the observed input, the predicted output, and the actual result. A shared Seed Memo URL helps reproduce the search conditions.

Report issues [here](https://github.com/DaisukeDaisuke/BattleEmulator/issues). Each [battle branch](#supported-battles) contains its own C++ implementation.

### Help wanted

- [ ] Exact or bounded optimization algorithms that can establish the quality of a winning route without depending solely on heuristic search.
- [ ] Better optimistic estimates of damage and action counts for branch-and-bound search.
- [ ] Selection of commands that distinguish ambiguous camera histories with the fewest additional observations.
- [ ] Measurements of initial seed phases on actual hardware under different conditions.
- [ ] Reproducing more of the game's camera, AI and reinforcement behavior.
- [ ] Debugging the emulator against actual hardware and moving verified numerical corrections between branches.

## Glossary

### LCG / CTable

The C table is a 64-bit linear congruential generator. Its state is updated by

```math
s_{n+1}=(\mathtt{0x5d588b656c078965}\,s_n+\mathtt{0x269ec3}) \bmod 2^{64}
```

The initial seed from the battle timer is 48 bits; that does not make the internal RNG state 48 bits.

[LCG constants and generator][lcg-h]

### RNG position

The index of the next random value to be consumed. It is part of a simulated battle state, not just a counter for displaying debug information. Changing a command can change the index without changing any visible HP value.

### Rotation Action

Several bosses have action tables in which each step of a rotation selects one of two possible actions. For a three-step rotation, a binary choice and the rotation position can be combined as follows:

| Rotation step | Random bit = 0 | Random bit = 1 |
|:---:|:---:|:---:|
| 0 | 0 | 1 |
| 1 | 2 | 3 |
| 2 | 4 | 5 |

The low bit of the generated high word supplies a binary choice. The current rotation step is part of the enemy's internal state. A table transition can terminate a rotation before it returns to the first step.

The action is therefore not determined by the random bit alone. It depends on both the RNG state and the boss's state.

### Verified winner

A command sequence, or a conditional policy when necessary, replayed against the original battle state and observed actions and accepted by the emulator's verification logic. This does not mean that it is the fastest possible winner or that an unmodeled hardware behavior has been ruled out.

## Disclaimer

The project does not distribute game ROMs or save data.

- [Policy on game data (Japanese)](https://www.dropbox.com/scl/fi/ljf4ij06fux9s2527dnyp/DQ9_BattleEmu_Readme.txt?rlkey=o5xmzegriye8krmni3ma7zg82&st=1x0aowuh&dl=0)
- [RTA CTable category regulations](https://www.speedrun.com/ja-JP/dq9?h=Any_Hero_Only-Japanese-Console-yes&x=q25p44gd-0nwgp5r8.1dk6kj4l-rn1gpw1n.qyz7zz41-ylq4dpvn.lx5wxzr1)
- [MIT License (battle core)](https://github.com/DaisukeDaisuke/BattleEmulator/blob/bilyouma_new_arugo/LICENSE)

The following notice concerns official game images, which are not covered by the battle-emulator software license.

> このページで利用している株式会社スクウェア・エニックスを代表とする共同著作者が権利を所有する画像の転載・配布は禁止いたします。  
> © 2009 ARMOR PROJECT/BIRD STUDIO/LEVEL-5/SQUARE ENIX All Rights Reserved.

[lcg-h]: https://github.com/DaisukeDaisuke/BattleEmulator/blob/bilyouma_new_arugo/lcg.h
[lcg-cpp]: https://github.com/DaisukeDaisuke/BattleEmulator/blob/bilyouma_new_arugo/lcg.cpp
[random-scale]: https://github.com/DaisukeDaisuke/BattleEmulator/blob/bilyouma_new_arugo/RandomScale.h
[knight-search]: https://github.com/DaisukeDaisuke/BattleEmulator/blob/reokonn_lv8_new_arugo/ReokonnSearch.cpp#L164-L175
[panderm-search]: https://github.com/DaisukeDaisuke/BattleEmulator/blob/bilyouma_new_arugo/BilyoumaSearch.cpp
[goreon-search]: https://github.com/DaisukeDaisuke/BattleEmulator/blob/goreonn_new_arugo/GoreonnSearch.cpp
[gernick-search]: https://github.com/DaisukeDaisuke/BattleEmulator/blob/gerunikku1_new_arugo/GerunikkuSearch.cpp
[kira-search]: https://github.com/DaisukeDaisuke/BattleEmulator/blob/kira_ama_new_arugo/KiraSearch.inc#L441-L565
