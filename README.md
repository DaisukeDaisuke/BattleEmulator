# metaru_new_arugo — メタルスライム単体戦（DQ9 JPN）

`BattleEmulator` 内の独立したルートから始まるブランチ。`gerunikku1_new_arugo` のフルカメラ、`slime_new_arugo` の戦闘順・照合と乱数スケーリング、`burudoga_v9_new_arugo` の素手表現を使用。UI は `bilyouma_new_arugo` 側の既存 Worker をそのまま使う。ここには UI、ROM、録画、セーブ、生成バイナリを含めない。

## WebAssembly

Emscripten、Node.js、Bash が必要。リポジトリ直下で次のいずれかを実行する。

```sh
BRANCH_NAME=metaru_new_arugo OUTPUT_DIR="$PWD/public" bash webassembly/build.sh
# 同じ指定を引数で渡す場合
bash webassembly/build.sh --branch metaru_new_arugo --output "$PWD/public"
```

- `public/branches/metaru_new_arugo/manifest.json`
- `public/branches/metaru_new_arugo/metaru/emulator.js`（SINGLE_FILE、variant `metaru`）

`bilyouma_new_arugo` のワークツリーや配信設定は変更しない。既存 UI のビルド対象にこのブランチを含めるには、配信側で対象ブランチ一覧に `metaru_new_arugo` を指定する。自動認識の新規ボス登録は含まない。

### 既存 Worker の入力

UI は先頭の `時 分 秒` を除き、残りを `wasm_prepare_input` に渡す。`vision_new.js` の `buildGroupedInput` と同じく `敵行動列-味方行動列-時系列ダメージ列-`。各列は空白区切り。最後の `-` の省略にも対応。

```text
0 1 39 197-196-8 2-
0 1 39 197 1-196 196-8 2 0 2-
0 1 40 1 1 1 197-25 26 61 58-1 1 1 0 10-
```

時刻は入力形式の例。ダメージ列には両側の物理攻撃、剣技、メラの表示値を**発生順**で並べる。回避・盾・0ダメージも `0`。ホイミや道具の回復、防御、無効のヒャド・バギ、逃げるは含めない。末尾でダメージの記録を止めてもよい。

|側|行動ID|
|---|---|
|敵|1 攻撃 / 197 メラ / 195 逃走 / 21 みとれ / 0 未行動|
|主人公|25 攻撃 / 196 メタル斬り（入力別名 1001） / 59 ドラゴン斬り / 27 防御 / 53 にげる|
|呪文|26 ホイミ / 61 ヒャド / 58 バギ|
|道具|23 やくそう / 198 上やくそう / 50 特やくそう|

素手はブルドーガと同じ `id | 65536`。攻撃は `65561`、防御は `65563`。装備中は通常の ID。素手の剣技は受け付けない。ゲルニック式の素手ビット `32768` も入力可。

時系列の短縮入力も可。例 `8 m2 0 m2`、`1 a1 1 h32 0 k0 10 v0`。数値は被ダメージ、`a` 通常攻撃、`g` ドラゴン斬り、`m` メタル斬り、`k` ヒャド、`v` バギ、`h数値` ホイミ、`herb数値` やくそう、`h` 特やくそう、`def` 防御、`x` 逃げる。1対1のため1ターン2行動。素手や敵の行動を明示する場合はグループ入力を使う。

公開関数は `wasm_prepare_input`、`wasm_get_last_error`、`wasm_bruteforce_range`、`wasm_get_found_seeds`、`wasm_get_turn_processed`、`wasm_search_dump`。準備成功時は1候補（`resultIndex=0`）。Worker が分割した `[startSeed,endSeed)` を扱い、範囲内で一致が1件のときだけシードを返す。複数の範囲を呼ぶたびに件数・処理ターン数を初期化する。探索には一致シードと準備済みの固定履歴を使い、出力の `startturn` は最後の固定ターンの0始まり番号。

## ネイティブ実行

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j4
./build/metaru --debug3 0x029adb04 --stats
./build/metaru --search 0x029adb04 m:m:8:2
./build/metaru --replay 0x029adb04 m m
./build/metaru --trace 0x02a9d06b a h i w
./build/metaru --replay 0x029adb04 b/off
./build/metaru --brute 0x029adb00 0x029adb10 m:m:8:2 m:a:0:2
./build/metaru --benchmark 0x029adb04 50000
./build/metaru --help
```

CLI の観測は `手:敵行動:被ダメ:与ダメまたは回復:主人公先行`。後ろは省略可、`*` は不問。CLI のみ `a/off` のように素手指定もできる。`--position` は消費済みの C 乱数数。`--branches` は固定入力に対応するカメラ履歴を列挙。`--benchmark` は同一プロセス内で探索、勝利経路再実行、表生成を含む時間を測定する（端末への書き出し時間は除外）。

## 戦闘と探索

`ddddda.png` の「あ」男・旅芸人Lv12、剣13。HP75 MP26、力37 素早さ47 身の守り34 器用さ45 魅力35 回復魔力33 攻撃魔力23 攻撃74 守備83 おしゃれ113。てつのつるぎ、せいどうの盾、おしゃれなバンダナ、てつのむねあて、てつのこて、皮のこしまき、てつのグリーブ、きんのブレスレット。素手時は武器だけ外し攻撃37。メタルスライムは録画のHP3、攻撃35 守備256 素早さ89。`--enemy-hp 4` は別初期値での計算用。

- 戦闘開始後の最初の行動順抽選直前が C 位置0。乱数状態は `0x02385f0c` の64ビット値。テーブルに保存するのは各位置への変換係数だけで、スキップした乱数は計算しない。
- メタル斬りは1、2、回避。通常攻撃は会心あり。敵逃走は撃破に数えない。自分の `にげる` は他ブランチと同様に**失敗して戦闘継続**のみをモデル化し、主人公の行動乱数と演出を省く。逃走成功の予測はしない。
- 探索は反復深化。固定手の後から最短撃破を探し、同じ残り手数以上で調べた完全一致状態を再利用する。標準は追加8ターン・10万遷移まで。上限到達は勝利不能の証明ではない。通常戦以外、複数敵、他職・別レベル、必殺技の実行、装備品の道具使用は対象外。
- 行動処理の後にゲルニック版カメラを実行。未確定の `row+4` が実際に参照された場合のみ分岐する。次の観測が同一なら状態を保持して先へ進み、異なれば共通手と番号付き結果だけで止める。結果を履歴に追加して再探索する。1対1では相手が現在の対象として除外されることが多く、毎ターン分岐するわけではない。
- `dumpTable` の `equip` は素手なら `off`、装備ありなら空欄。`aD` は主人公の与ダメージまたは回復量、`eD1` は被ダメージ、`ini=yes` は主人公先行。通常表の `ehp` は計算上の残HPで、分岐の見分けや入力には不要。

## JPN 実測用ツール

```sh
python3 tools/observe.py ~/metaru_mae.dsm --frames 777 1200 1690
python3 tools/observe.py ~/metar2.dsm --dst ~/metaru_mae.dst --frames 740 1700 2180 2810 3394 4942
```

`~/tools/desmume` の v9 ソースをローカルの作業コピーでビルドし、`~/Ctable_jp.lua` の有効な `registerexec` のアドレスを抽出して ARM9 を観測する。Luaの書き換え処理は実行しない。`~/tools/baserom_dqix_jpn.nds` のCRC検査は有効。`--work`（既定 `.work/`）以下に `calls.jsonl`、`hits.txt`、フレーム状態、画像を出力。`calls.jsonl` の C と BT は別。勝利後の演出まで進めると戦闘終了後の乱数も含む。`tools/watch.cpp` は v9 ランナー用（GPL-2.0-or-later）。

v4 の `dq9-code.py` では JPN `src/Util/Random.cpp` と `src/Combat/Main/BasicAttackCalculation.cpp` を参照。追加のメタル判定は戦闘時の overlay 24、`021e81a0` と `021e81f4` の呼出順を使用した。`metar2.dsm` は同名DSTがないため `metaru_mae.dst` と組み合わせ、オリジナル入力で確認できるのはバギまでの4ターン。以降の入力は「さくせん」画面に入る。
