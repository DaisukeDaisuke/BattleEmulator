# がいこつ戦 — gaikotu_new_arugo

## Lv7 バンダナ・がいこつ2体

`gaikotu_new_arugo` の通常ビルドで `gaikotu_pair_lv7` も生成する。配信先ディレクトリは共通だが、Frontend の構成名は `gaikotu_pair_new_arugo`。単体の 1vs1 ALL には参加しない。

`Pair.cpp` に `-DGAIKOTU_PAIR_SEARCH` を付けると、Lv7・バンダナ用の勝利探索を有効にする。Aを先に攻撃し、倒した後はBを攻撃する。各個体の初期HPは独立に34～42。攻撃、ドラゴン斬り、ホイミ、やくそう、防御から、観測で区別できない全候補で勝てる手を追加16ターン・10万遷移・ブラウザでは約1.47秒を上限に反復深化で探す。分岐前の共通手までを表示し、次の観測で再探索する。予算内に手が見つからなかった場合は勝利不能を意味しない。

ブラウザ入力例（時分秒を除く）：`herbs=6 hp=32 mp=15 pair pre 25 13/1001 13 1 15 26 38`。`pre` は先制時だけ。各ターンの行動IDと表示値を順に並べ、`/` で区切る。敵Aは1・181、Bは1001・1181、個体未読は2001・2181。防御の値は0、未読の回復量は `?`。初期HP・MP・やくそうの指定は省略可。

## v6 自動デバッグ君向けネイティブアダプター

`Pair.cpp` は単体・2体のOCR履歴照合用。従来の単体版CLIとWASMは従来通り。`camera/build_freecam_fast_generated.mjs` をNodeで実行後、`Pair.cpp camera.cpp` をC++20・`-ffp-contract=off` でビルドする（`BattleEmulator.cpp` は取り込み済み）。`-DPAIR_LEVEL=6 -DPAIR_CAP=0 -DPAIR_PRE=0` でレベル、皮のぼうし、先制を指定し、単体は `-DPAIR_SINGLE` を追加。

`caller lo hi budgetMs input command...` は半開区間で照合。`input` は `敵列-味方列-行動ID 表示値 .../次のメニュー...`。Bの行動IDには1000を加算し、回復は上限適用後。候補の敵HPは各34～42。特定後は `GAIKOTU_PAIR_SEARCH` 有効時に探索した共通手を返し、未発見時と無効時は従来のA優先通常攻撃に戻る。`-DERU_REPLAY -DPAIR_HP_A=36 -DPAIR_HP_B=36`（単体時Bは0）で診断専用の `replay seed command[:endC]...` を生成。`endC` は16進、カメラ候補の選別にのみ使用する。

## 従来の単体版

DQ9 JPN、旅芸人Lv6／Lv7、敵ID `0x55`。履歴を引き継がない独立ブランチ。`metaru_new_arugo` のカメラ・C乱数・Worker API、`slime_new_arugo` の物理ダメージ、`gerunikku1_new_arugo` と `naitoritti_new_arugo` の状態変化処理を参考にした。ROM、DST、テスト、ビルド生成物は含まない。

## WebAssembly

Emscripten、Node.js、Bashを用意し、リポジトリ直下でFrontendのCIと同様に実行する。

```bash
BRANCH_NAME=gaikotu_new_arugo OUTPUT_DIR="$PWD/dist" bash webassembly/build.sh
# 同じ指定を引数で渡す場合
bash webassembly/build.sh --branch gaikotu_new_arugo --output "$PWD/dist"
```

`dist/branches/gaikotu_new_arugo/manifest.json` と `gaikotu_lv6`、`gaikotu_lv6_cap`、`gaikotu_lv7`、`gaikotu_pair_lv7` の各 `emulator.js` を生成する。各モジュールはSINGLE_FILE。`Frontend` の配信リストやOCR辞書はこのブランチからは変更しない。

`Frontend/public/worker.js` と同じ8関数を公開。`wasm_prepare_input` に時分秒を除いた入力を渡す。成功は1（resultIndex=0）、失敗は0で `wasm_get_last_error` に理由を返す。`wasm_bruteforce_range(index,start,end)` は半開区間を照合し、一意の場合のみseedを返す。各呼び出しで件数と処理数をリセットし、複数variantの重複排除用に一致seedを10進で出力する。`wasm_get_found_seeds`、`wasm_get_turn_processed`、`wasm_get_found_turn`、`wasm_get_input_turns(index)` で件数等を取得。敵だけを観測した最終ターンは主人公入力待ち。`wasm_search_dump(index,seed,numThreads,dropbug)` の文字列はモジュールが所有する。並列分割はWorker側、ドロップ調整なし。

### 入力

OCRはレオコーンと同じ時系列形式。例：`hp=46 13 a10 13 h26 13 a11 13 a10 12 herb37-1 25 1 1 25 1 25 1-`。末尾の発生元列は打撃のみ。ホイミとやくそうは緑の表示値を付け、未読時は `h`・`herb` として量だけ不問にする。満タンになる回復は上限以上なら一致。

旧形式 `敵行動列-主人公行動列-時系列ダメージ列[-発生元列-]` も利用可能。打撃だけの履歴では回復量を不問とする。発生元は行動ID列または `EAEA` のような敵味方列。

```text
1-25-13 10-1 25-
hp=32 pre 181-25 25-12 13 11-25 181 25-
0 181-25 25-12 13 11-25 181 25-
```

- 敵：1 攻撃、181 かぶと割り。先制の初手は敵行動列の先頭に0を置くか、入力先頭に `pre` を付ける。レベルからは決めない。
- 主人公：25 攻撃、59 ドラゴン斬り、26 ホイミ、23 やくそう、27 防御、53 逃走失敗。素手はIDに65536を加算（32768も可）。素手での剣技は不可。敵先行で死亡し未行動の場合は末尾の主人公IDを0にできる。
- オプション：`hp=36 mp=15 herbs=7 ehp=35` の形で入力の前に置く。`cap` はLv6の皮のぼうし。敵HPは未指定を推奨。
- 短縮入力：`13 a10 12 a11`、`pre a12 k13 a11` など。数値は敵の攻撃、`k` はかぶと割り、`a` は攻撃、`d` はドラゴン斬り、`h` はホイミ、`y` はやくそう、`def` は防御。

## ネイティブ

```bash
cmake -S . -B /tmp/gaikotu-build -DCMAKE_BUILD_TYPE=Release
cmake --build /tmp/gaikotu-build -j4
G=/tmp/gaikotu-build/gaikotu
$G --search 0x36d41e9bfa --level 6 --hp 36 --stats
$G --replay 0x36d41e9bfa --level 6 --enemy-hp 35 b h y d a a a
$G --trace 0x7c0bc43779 --level 7 --preemptive --enemy-hp 39 a a
$G --brute 0x7c0bc43000 0x7c0bc44000 --level 7 --preemptive a:none:0:13 a:k:12:11
$G --help
```

観測は `手:敵行動:被ダメ:与ダメまたは回復量:主人公先行0/1`。後ろは省略可、`*` は不問。`--position` は消費済みのC乱数数。`--hp` は主人公の現在HPで、回復上限は変えない。`--mp`、`--herbs`、`--cap`、`--preemptive` も指定できる。

|旅芸人|現在HP／最大|現在MP／最大|攻撃／素手|守備|素早さ|薬草|
|---|---:|---:|---:|---:|---:|---:|
|Lv6|36／46|15／15|42／23|43|26|7|
|Lv7|32／51|15／17|44／25|45|29|6|

レイピア、皮の盾、おしゃれなバンダナ、うろこのよろい、天使のタイツ、天使のブーツ、剣3。がいこつは攻撃48・守備40・素早さ54。敵HPは34～42の範囲を保持し、`--enemy-hp N` で個体を固定できる。HP半分・1/4・撃破の判定が異なるところでのみ候補区間を分割し、カメラの未確定状態も保持する。複数の候補と一致したseedは1件として数える。

探索は反復深化。見分けられない候補には同じ手を選び、表示結果が分かれる場合は各結果に勝ち筋があることを確認して共通手まで表示する。その先は実際の観測を追記して再探索する。既定は追加8ターン・10万遷移。打ち切りは勝利不能を意味しない。逃走失敗は固定履歴専用で、探索で逃走成功を勝ち扱いしない。

## v10 フィールド移動と背景閾値

`~/2222/gaikotu_*.dst` のフィールドから移動して確認。下表のFはDST読み込みからのフレーム。HPはその接触例でありマップに固定された値ではない。

|DSTの接尾辞|移動|接触F|敵HP|開始・指定|
|---|---|---:|---:|---|
|lv6_iseki|上25F|30|39|通常|
|lv6_mori|右上21F|26|40|通常、`--cap --hp 38`|
|lv6_nisi|下27F|31|39|通常|
|lv6_tou|左20F|21|35|通常、`--cap`|
|lv6_tou_soubi|左24F|29|35|通常|
|lv7_nisi|右20F|17|38|通常|
|lv7_tou_soubi|左上24F|10|39|先制、`--preemptive`|
|lv7_tou_soubi|下22F→左上34F|46|39|通常|
|lv7_iseki|右下21F|22|38・36・35|3体、対象外|

先制の「まだこちらにきづいていない！」では初回だけ主人公の行動順を1回抽選し、敵の抽選・行動はない。通常の主人公先行とは別。3体の出現文も単体と同じなので文言だけでは識別できない。

`Frontend/public/vision_new.js` の `battleThresholds` 向けの測定案は `gaikotu: ['がいこつ', 90, .55, .51, .55, .51]`。背景中央値は出現時に東塔・遺跡120、西塔104、森112、暗転時40～70台。かぶと割りのOCR候補は `/かぶと[割わ連]り/`。通常遭遇のBGM補正測定値は城単体約−262 ms、森単体約−290 ms。v10ネイティブ映像での値であり、配信映像用には未調整。

### 確認範囲

v5自動テストのフィールド移動付きv10ログ32戦・109メニューを、既知の初期HPと開始条件でBE再生。主人公・敵HP、打撃ダメージ、消費数、終戦時を含む64bit Cの差分なし。通常攻撃中心で、防御・ホイミ・やくそう・ドラゴン斬りの混合例を含む。敵HP未知での全探索、長期の状態変化、ブラウザWorkerからの通し動作はこの照合の対象外。
