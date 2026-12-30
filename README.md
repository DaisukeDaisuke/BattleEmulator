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

Each candidate is executed until the first disagreement with the observed battle. There is no reason to simulate the next ten turns of a seed that already produced the wrong damage on the first turn.

It is also important **not to stop at the first matching seed**. A short observation can be reproduced by several seeds. The first match is not necessarily the correct one.

### Can we avoid searching most of those one million seeds?

Yes, if the timing assumption is valid.

The Nintendo DS display frame contains 355 × 263 × 6 clock cycles. In units of the battle timer, one frame is therefore

```math
P = \frac{355 \cdot 263 \cdot 6}{64}
  = \frac{280095}{32}
  = 8752.96875
```

If the game reads the timer at a consistent point in the frame, the difference between two battle seeds acquired during the same game session should be close to an integer multiple of this period.

Rounding the period to 8753 is a tempting mistake. The error is only 0.03125 ticks per frame, but after 1024 frames it becomes 32 ticks, which is already as large as the radius of our initial phase window.

The implementation instead multiplies the seed by 32 and works with the exact integer period 280095.

The first search uses a window centered at -40 ticks relative to each frame boundary, with a radius of 32 ticks. These two offsets are empirical parameters, **not mathematical consequences of the hardware clock**. Once a reference seed has been found during the same session, a relative window of ±24 ticks can be used. The automatic timer can also check the estimated frame and its immediate neighbors first: at most 195 integer candidates across the three ±32-tick windows.

| Morag demo, 4 Web Workers | Candidates | Seed search | Result |
|---|---:|---:|---|
| Full 2-second interval | 1,047,311 | 39 ms | `0x3fdbb27` |
| Initial phase windows | 7,684 | 3 ms | `0x3fdbb27` |

This is a reduction in candidates by a factor of about 136, not a 136-fold increase in CPU speed.

However, the Ragin' Contagion demo has seed `0xa467660`, whose signed phase is +264.46875 ticks. It lies outside the initial window. A phase-filtered search can miss the correct seed, and a unique result within the window does not prove uniqueness in the full interval.

[Implementation in app.js](./public/app.js#L1437-L1480) · [Search and fallback](./public/app.js#L1893-L2026)

### Why do we use brute force instead of a rainbow table?

The actual battle RNG is a 64-bit linear congruential generator (LCG), but the seed identification problem is not simply inverting one LCG output.

What the player observes is a damage value or an enemy action. A large range of random values can produce the same observation. The next observation depends on the command selected, the current battle state, and the number of random values consumed along the way.

A lookup table built around one particular action sequence would be of limited use when the player takes a different route. It would also need to be regenerated whenever a mistake in the battle implementation is corrected.

Even direct indexing by time gives hundreds of thousands of seed candidates per second. If each candidate requires just 8 bytes, storing a day's worth would already approach 362 GB before storing any observation or action information. The LCG itself is cheap enough to regenerate; storing a large table is not automatically an optimization.

Direct enumeration with early exits is a simple, maintainable baseline against which more elaborate indexing methods should be measured.

### Why do the BruteForcer and Searcher have different RNG implementations?

The BruteForcer changes the seed for every candidate. Most candidates are rejected before the end of the observed battle. Precomputing thousands of random values for each seed would waste time and memory.

The Searcher, on the other hand, repeatedly visits random positions belonging to the same seed. Its branches may go back to the same random number hundreds or thousands of times.

The [Ragin' Contagion RNG][lcg-h] therefore has two modes:

- For seed enumeration, generate the requested value on demand. Skipped positions can be advanced without constructing the intervening samples.
- For tactical search, precompute a table of random values and frequently used floating-point transformations. Search branches carry a random position and can reuse the same table.

The jump-ahead operation is also interesting. One LCG step is an affine transformation

```math
f(x) = ax + c \pmod{2^{64}}
```

Repeated application can be expressed as another affine transformation. In particular,

```math
f^2(x) = a^2x + c(a+1) \pmod{2^{64}}
```

Squaring and composing these transformations makes it possible to advance by n steps in O(log n) rather than O(n). The use of unsigned 64-bit arithmetic supplies the required modular overflow behavior.

[Jump-ahead implementation][lcg-cpp]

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

The old approximation places this value on one side of the decision boundary; the actual rounded computation places it on the other.

One incorrect branch can invalidate the rest of a battle. If the two enemy actions consume different numbers of random values, even the subsequent RNG position can become wrong.

The current [RandomScale.h][random-scale] in the Ragin' Contagion branch contains a more elaborate implementation. Among other things, it:

- Reconstructs the binary32 spacing from the high word of the LCG output.
- Reconstructs rounding using integer operations and saturates the result to the expected range.
- Computes decision thresholds at compile time for common random ranges.
- Prevents fusion of floating-point operations where an intermediate rounding is required.

For example, the 2-way choice reduces to a comparison against a compile-time threshold. The 100-way case uses 99 precomputed boundaries. This is much more interesting than simply replacing division with a bit shift: precision and speed are being optimized together.

The existence of this implementation does not imply that all battle branches have been migrated to it.

### Why not simply use the damage displayed by the game?

Because the screen is not a complete representation of the battle state.

Suppose a multi-target attack deals a total of 46 damage to the first enemy and 122 to the second. In the relevant multi-hit display rule, the game reports

```math
\frac{46+122}{2}=84
```

The displayed value is the average over damaged enemies, not an average over individual hits.

An emulator that subtracts 84 HP from both enemies would reproduce the displayed number perfectly while simulating the wrong battle. An enemy could die at the wrong time and cause all subsequent action selection and RNG consumption to diverge.

The emulator must update each enemy's actual HP independently and calculate the displayed value separately.

[See the Gernick (ゲルニック将軍) implementation](https://github.com/DaisukeDaisuke/BattleEmulator/blob/gerunikku1_new_arugo/BattleEmulator.cpp#L1222-L1244)

### Why would an optimizer remove the hero's sword before defending?

In the Lv8 Wight Knight configuration, the hero has 57 attack with the sword and 28 attack without it.

One would expect the attack stat to be irrelevant when defending. However, the defense processing includes a damage calculation against the hero's own defense. With the lower attack value, there are cases in which this computation consumes one fewer random number.

The hero can equip the sword again on the following turn, restoring the attack stat to 57. The random number position does not return to its previous value.

This is why a battle optimizer cannot simply classify a command according to the amount of damage, healing, or defense it provides. The command also selects a path through the random number sequence. Two paths with the same HP and equipment may have completely different futures.

[See the Wight Knight optimizer][knight-search]

## Optimization Algorithms

### Is the shortest battle the battle with the fewest turns?

Not necessarily.

If the hero kills the boss before the boss acts, the battle can end with one fewer enemy action even though the number of turns is the same.

The [ゴレオン将軍 searcher][goreon-search] compares the number of recorded action events first, and then the number of equipment changes. Ragin' Contagion also compares cursor movement after its first two cost components.

In other battles, survival at the end of the fight is not sufficient. The first form of Ganasadai, for example, [requires at least 200 HP and 6 MP](https://github.com/DaisukeDaisuke/BattleEmulator/blob/ganasadai1_new_arugo/GanasadaiSearch.h#L39-L47) at victory. A finish with 199 HP is not a solution to that search problem, even if all enemies are dead.

Mechanically the battles have much in common. Mathematically, the optimization objectives and constraints can be quite different.

### A* vs. brute force + beam search

The original battle emulators went through several generations of search algorithms.

| Version | Algorithm | Development history |
|:--:|---|---|
| v2 🦍 | Best-first search | An early implementation, retained in older branches |
| v4 🔍 | A* | Improved search, but expensive to port and maintain |
| v6 🔍⚡ | Enhanced A* | A reworked A*-based implementation |
| v7 💥🐎 | First five turns brute force + beam search | Abandoned after losing to v6 in the original comparison |

The old [Ragin' Contagion README][legacy-readme] recorded an important result: v7 could execute turns very quickly, but still produced worse tactical search results than v6.

It is easy to mistake a fast state transition for a fast optimizer. Imagine that one algorithm evaluates twice as many states per second but spends most of its time investigating useless paths. An algorithm with more expensive state expansion can win if it investigates the right part of the search space.

The useful metric is not only turns per second, but also the quality of the best verified solution found within the available time.

### Why use beam search again if v7 failed?

The problem with a conventional beam search is that weak-looking partial solutions are discarded before we know how good they will become.

In a randomized battle, a path that dealt little damage in the last turn may lead to a critical hit or an important special-charge opportunity in a later turn. A path that dealt excellent damage might instead lead to an unavoidable death.

Modern Ragin' Contagion search uses a different combination of techniques. The current [SearchRequest][panderm-entry] invokes the dedicated searcher with a 1500 ms budget and limits the search horizon to the observed prefix plus 25 turns (also subject to the searcher's overall limit).

The selected configuration starts at beam width 32, expands the width by a factor of four, alternates with a damage-focused configuration, and repairs the tail of an existing winning sequence. The code preserves many alternative configurations to compare the effect of each heuristic.

A simplified view of the current strategy (all passes share the same time budget):

```mermaid
flowchart TD
    A[Confirmed battle prefix] --> B[Beam width 32]
    B --> C[Try suffix repair and damage-first pass]
    C --> D{More widths and time?}
    D -->|Yes| E[Multiply width by four]
    E --> B
    D -->|No| F[Grouped search if time remains]
    F --> G[Return best verified winner, if any]
    B -. Candidate wins .-> H[Full replay and incumbent update]
    C -. Candidate wins .-> H
    F -. Candidate wins .-> H
```

The normal beam reserves space for different phases of special charge, Acrobat Star and impaired states instead of allowing the global damage ranking to consume every slot. A later grouped search approximately distinguishes paths by RNG position, camera state, effect duration, status ailments, and remaining resources.

The two modes have a fundamentally different treatment of state equality. The normal beam checks the semantic state after a hash match; two different states must not be discarded as duplicates merely because their hashes collide. The grouped search deliberately uses a lossy representation to preserve diversity at bounded cost. It is a heuristic, not exact duplicate elimination.

Every accepted winning route is replayed from the original seed and initial state, including the actual observed prefix. It must reproduce the final state and the equipment-change count. Replay catches invalid routes; it cannot prove that the route is globally optimal.

This is not evidence that beam search in general is superior to A*. It is evidence that the original v7 comparison should not be interpreted as a verdict on every possible beam-search design.

[Current Ragin' Contagion optimizer][panderm-search]

### Why is finding one winning route so valuable?

In the [ゴレオン将軍 optimizer][goreon-search], a short initial beam search exists partly to provide an upper bound for another search.

Suppose we find a verified solution costing U action events. We can discard a branch once it exceeds U events. A branch that can tie U may still be worth investigating if it can improve the secondary objective.

Now suppose an optimistic calculation says that a partial state needs at least L more events. If the events already performed plus L exceed U, the entire branch can be rejected.

The difficulty is constructing a lower bound that is useful without accidentally pruning the true optimum. Goreon's search estimates optimistic damage over the remaining actions, taking resource availability and attack preparation into account.

The two searches therefore have different jobs:

- A fast heuristic search supplies a good **upper bound** as soon as possible.
- A bounded search uses that upper bound and optimistic estimates to eliminate unpromising branches while looking for a better solution.

An early mediocre winner is still extremely useful. A proved lower bound and a verified upper bound that meet would be better still.

## Known Issues

### A unique seed does not necessarily determine a unique future

The battle RNG is deterministic. The problem is that the screen does not reveal the entire state of the game.

The camera can also consume random numbers. Different camera histories can produce identical visible battle observations while leaving different RNG positions or different internal camera states.

In other words, even after finding a unique seed, the emulator may have several possible versions of the current battle state.

The [Gernick optimizer][gernick-search] chooses the first compatible history in a stable order as a reference for tactical search, rather than selecting whichever hidden history happens to have the best predicted outcome. Where several histories remain, it can offer a common command and wait for additional observations.

The [キラーアーマー battle][kira-search] takes a different approach: an AND/OR search over the remaining possibilities.

```mermaid
flowchart TD
    R["Possible current states"] --> A["OR: choose a command"]
    R --> B["OR: choose another command"]
    A --> C["AND: visible outcome 1"]
    A --> D["AND: visible outcome 2"]
    C --> W1["Continue with strategy 1"]
    D --> W2["Continue with strategy 2"]
```

Choosing a command is an OR decision because the player controls it. The different possible observations are AND branches because the player cannot choose which hidden history actually happened.

A tactical policy is accepted only when the represented branches are replayed and verified to win. The cost used to compare these policies is the worst cost among their branches. The repair procedure concentrates on the branches responsible for the current worst cost.

Notice that this is no longer the problem of finding a single shortest sequence of actions. It is the problem of finding a conditional strategy under partial observability.

This guarantee concerns the modeled candidate states and the emulator's rules, not every possible unmodeled behavior of the actual game. Camera and reinforcement placement still contain unresolved reverse-engineering problems.

### Why has a four-character party emulator not been developed?

A solo battle emulator is not a general battle engine with three empty party slots.

A four-character party introduces the AI action selection system, coordinated attacks, ally-targeted effects, and additional camera decisions. The camera's choice between fixed and free camera depends on systems not fully represented by the battle RNG alone.

Some of these decisions affect RNG consumption. A perfect implementation of the damage formula is then insufficient to predict the next random position.

Supporting several enemies or reinforcements in a solo fight is not equivalent to reproducing a four-character party. This is still a reverse-engineering problem as much as an optimization problem.

### Other limitations

- The キラーアーマー implementation uses observational approximations for reinforcement placement and weapon-dependent approach distances.
- The Metal Slime configuration models a one-on-one fight. The hero's escape command models the failed escape that continues the battle.
- The initial phase window is empirical and may exclude a true seed.
- A search that reaches its time, expansion or depth limit without finding a win has not necessarily proved defeat.
- Battle branches are snapshots of different stages of development. There is no automatic mechanism that ports every numerical correction or search improvement to all branches.

## Benchmark

### Why is the Searcher so much slower than the BruteForcer?

A seed scan and an optimization search are not the same workload.

Historical measurements from the old [Ragin' Contagion README][legacy-readme] illustrate the difference.

**Historical results (v6-era implementations)**

- Native: Intel Core i7-14700F at 4.5 GHz, Windows 11 25H2, MSBuild, reported -O3
- WebAssembly: Brave, reported -O3

| Boss | BruteForcer x86-64 | Searcher x86-64 | BruteForcer WASM | Searcher WASM |
|---|---:|---:|---:|---:|
| Wight Knight | 17,074,700 | 2,544,600 | 16,350,000 | 1,830,000 |
| Morag | 19,800,800 | 1,187,300 | 15,310,000 | 840,000 |
| Ragin' Contagion | 14,676,800 | 1,963,200 | 13,340,000 | 1,710,000 |
| Master of Nu'un | 24,663,100 | 1,407,700 | 15,180,000 | 1,150,000 |
| Lleviathan | 23,277,000 | 1,462,900 | 15,400,000 | 1,170,000 |

Unit: processed turns per second.

For Ragin' Contagion, 13.34 million versus 1.71 million WASM turns per second is a difference of about 7.8 times. At an assumed frequency of 4.5 GHz, the old native measurements correspond to approximately 307 cycles per turn in the BruteForcer and 2292 cycles per turn in the Searcher. These are estimates obtained by dividing the nominal frequency by throughput, not measurements from hardware performance counters.

The old implementation relied on an expensive priority queue. It also had to manage search nodes, copy states, compute priorities, and decide which paths to preserve. Preallocated memory alleviates allocation costs but does not eliminate all of this work.

This helps explain why many modern implementations use layer-wise expansion, partial sorting, grouped state selection and local repair. It does not establish that the current searchers are faster than the old ones: a proper comparison would require the same battle, seed, observation prefix, time budget and solution-quality metric.

### Current WASM seed enumeration measurements

These measurements concern seed matching only, not tactical search.

- Intel Core i7-14700F / Ubuntu VM / Chrome Headless 161
- Published WASM build `52686110500-1`, one Web Worker
- Full interval `[94,000,000, 95,000,000)`, without phase filtering
- One warm-up followed by the median of five measurements of `wasm_bruteforce_range`
- Excludes module loading, input parsing, tactical search and rendering

| Boss | Time for one million seeds | Processed turns/s |
|---|---:|---:|
| Wight Knight | 50.6 ms | 19,760,000 |
| Morag | 57.4 ms | 19,000,000 |
| Ragin' Contagion | 70.3 ms | 14,220,000 |
| Gernick | 295.0 ms | 3,390,000 |
| キラーアーマー | 190.2 ms | 5,260,000 |

The number of turns executed is not the number of seeds inspected. Some candidates are rejected after one turn and others after several. For example, the Anon benchmark processed 1,171,949 turns while checking one million seeds.

The results describe the workloads measured, not an apples-to-apples ranking of optimizer quality or a direct speedup over the historical measurements.

<details>
<summary>Results for all 25 branches</summary>

| Battle | Configuration | 1,000,000 seeds | 10,000 turns/s |
|---|---|---:|---:|
| スライム戦 | `slime` | 424.3 ms | 236 |
| ブルドーガ | `burudoga_lv2_tate_soldier` | 42.8 ms | 2,355 |
| なぞの黒騎士 | `reokonn_v6` | 50.6 ms | 1,976 |
| 妖女イシュダル | `isilyudaru_v6` | 57.4 ms | 1,900 |
| メタルスライム | `metaru` | 115.6 ms | 881 |
| 病魔パンデルム | `bilyouma_v6` | 70.3 ms | 1,422 |
| 魔神ジャダーマ | `zilyadama_v6_tamahane` | 43.3 ms | 2,310 |
| ぬしさま 1 | `nusisama1_v6_tamahane` | 50.1 ms | 1,998 |
| 石の番人 | `isinobannninn_v6` | 117.0 ms | 930 |
| 妖毒虫ズオー | `zuo_v6` | 91.7 ms | 1,123 |
| アノン | `anonn_v6` | 97.8 ms | 1,198 |
| 呪幻師シャルマナ | `silyarumana_v6` | 95.3 ms | 1,051 |
| 魔教師エルシオン | `erusionn_v6` | 106.7 ms | 937 |
| 大怪像ガドンゴ | `gadonngo_v6` | 91.1 ms | 1,184 |
| グレイナル | `gureinaru_v6` | 74.0 ms | 1,351 |
| ゴレオン将軍 | `goreonn_v6` | 97.8 ms | 1,032 |
| ゲルニック将軍 | `gerunikku1_gouketu` | 295.0 ms | 339 |
| ギュメイ将軍 1 | `gilyumei1_v6` | 50.4 ms | 1,984 |
| 暗黒皇帝ガナサダイ 1 | `ganasadai1_gouketu` | 49.5 ms | 2,021 |
| 暗黒皇帝ガナサダイ 2 | `ganasadai2_gouketu` | 86.7 ms | 1,153 |
| キラーアーマー | `kira_ama` | 190.2 ms | 526 |
| 堕天使エルギオス 1 | `erugiosu_1_gouketu` | 57.2 ms | 1,748 |
| 闇竜バルボロス | `baruborosu_gouketu` | 86.4 ms | 1,157 |
| 堕天使エルギオス 2 | `erugiosu_gouketu` | 78.8 ms | 1,269 |
| ぬしさま 2 | `nusisama2_v6` | 73.8 ms | 1,355 |

</details>

[Original measurement protocol and results](https://github.com/DaisukeDaisuke/BattleEmulator/blob/b41e09a4706605e54b19498cded59820a7c38159/README.md#benchmark)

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

A public name such as `bilyouma_v6` identifies the web configuration; it does not establish that the configuration still uses the historical v6 optimizer. The actual source branch is the authority for the implementation.

[Detailed optimizer index from the previous README](https://github.com/DaisukeDaisuke/BattleEmulator/blob/b41e09a4706605e54b19498cded59820a7c38159/README.md#optimization-algorithms)

### Why not use machine learning?

If a full battle state and its RNG position are available, we can execute a candidate command and calculate its outcome. The problem is finding the action sequence in a very large search space, not learning an unknown damage distribution from examples.

Machine learning could potentially provide a useful search heuristic. But it is not necessary to run a search, and a learned evaluation alone would not prove either battle correctness or optimality.

An important property of the emulator is that a proposed solution can be replayed. The same verification is necessary regardless of how the sequence was discovered.

### Why C++ instead of Rust or C?

Because C++ is the language the original developer knows best.

It also provides the low-level control, compile-time evaluation and efficient memory layouts needed for the battle simulation and search. We can specialize the battle implementation and compile it to WebAssembly without having to implement the emulator again in JavaScript.

There is no claim that another systems language could not achieve the same performance.

### Why not read memory from the running game?

The point of the project is to reconstruct the relevant state from the information available during a run, not to read hidden game state directly. The applicable RTA rules determine what assistance is permitted. See the linked CTable regulations below.

## Contribution

The most useful bug report is not simply that the prediction was wrong. It is **the first action at which the prediction and the hardware disagree.**

Please include the battle and configuration, the observed input, the predicted output, and the actual result. A shared Seed Memo URL helps reproduce the search conditions.

Report issues [here](https://github.com/DaisukeDaisuke/BattleEmulator/issues). Each [battle branch](#quick-start) contains its own C++ implementation.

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

[legacy-readme]: https://github.com/DaisukeDaisuke/BattleEmulator/blob/bilyouma_new_arugo/README.md
[lcg-h]: https://github.com/DaisukeDaisuke/BattleEmulator/blob/bilyouma_new_arugo/lcg.h
[lcg-cpp]: https://github.com/DaisukeDaisuke/BattleEmulator/blob/bilyouma_new_arugo/lcg.cpp
[random-scale]: https://github.com/DaisukeDaisuke/BattleEmulator/blob/bilyouma_new_arugo/RandomScale.h
[knight-search]: https://github.com/DaisukeDaisuke/BattleEmulator/blob/reokonn_lv8_new_arugo/ReokonnSearch.cpp#L164-L175
[panderm-search]: https://github.com/DaisukeDaisuke/BattleEmulator/blob/bilyouma_new_arugo/BilyoumaSearch.cpp
[panderm-entry]: https://github.com/DaisukeDaisuke/BattleEmulator/blob/bilyouma_new_arugo/main.cpp#L727-L747
[goreon-search]: https://github.com/DaisukeDaisuke/BattleEmulator/blob/goreonn_new_arugo/GoreonnSearch.cpp
[gernick-search]: https://github.com/DaisukeDaisuke/BattleEmulator/blob/gerunikku1_new_arugo/GerunikkuSearch.cpp
[kira-search]: https://github.com/DaisukeDaisuke/BattleEmulator/blob/kira_ama_new_arugo/KiraSearch.inc#L441-L565
