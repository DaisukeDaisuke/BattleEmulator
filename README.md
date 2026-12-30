# キラーアーマー戦 / kira_ama_new_arugo

DQ9 JPN カデスかんし塔2Fのイベント戦（敵ID `0x12a`、`kira-ama.dst` の戦闘メニューを起点）。フィールドの通常個体 `0x79` と行動表が異なる。主人公は僧侶Lv47、HP297 MP158、攻撃306（素手161）、守備278、素早さ184、回復魔力230。敵はHP454 MP32、攻撃172、守備220、素早さ117。

## ビルド

```sh
cmake -S . -B /tmp/kira-build -DCMAKE_BUILD_TYPE=Release
cmake --build /tmp/kira-build -j3
bash webassembly/build.sh --branch kira_ama_new_arugo --output /tmp/kira-web
```

C++20、Node.js、WASM には Emscripten が必要。ヘッダは付属のバイナリと CSV から生成する。採掘し直す場合のみ `node camera/build_freecam_metadata.mjs "$HOME/BattleArrow-main (1).zip" "$HOME/tools/baserom_dqix_jpn.nds"`。ROM、DST は実行時には不要。

## 操作

```sh
K=/tmp/kira-build/kira_ama
$K --trace-main-sequence 0x5c74b8a 0 25:sude 25:sude 25:on
$K --trace-camera-sequence 0x5cc1a6d 0 25 25 25 25
$K --frontend-range 0x5cc1a6c 0x5cc1a6e '197-25-94-A'
$K --search 0x5cc1a6d '197-25-94-A'
```

- `SEED` は戦闘開始時のC初期値（10進または `0x`）。シーケンス第2引数は消費済みの個数。0から始める。
- 主人公: `25` 通常攻撃、`27` 防御、`34` さみだれづき、`44` しっぷうづき、`45` 一閃づき、`62` ためる、`69` けものづき、`70` きゅうしょづき、`71` ザキ、`72` ザラキ。眠り中の自動ターンはコマンドを消費せず進行する（明示指定は `46`）。
- `25:1` はキラーアーマー、`25:2` 以降は増援のスロット。省略時は先頭の生存敵。`25:sude`（32793）、`25:1:on` のほか、従来の action 下位13bit、target bit13–14、素手bit15に対応。素手では槍技不可。カメラ仮説固定時のみ `(row+1)<<16 | param5<<20` を加える。
- 敵: `1` 攻撃、`21` 見とれ、`196` ラリホーマ、`197` ベホマスライム呼び、`198` やいばくだき、`199` ベホマ。
- 観測形式 `敵行動-主人公コマンド-時系列ダメージ[-発生元]`。列内は空白区切り。打撃はミス/ガードも0として含め、さみだれは各発を記録。状態技・即死呪文・回復の内部ダメージ計算は含めない。発生元は `AEEA` 形式か行動ID列。
- 映像入力では、さみだれづき1行動を表示値1個で照合できる。発生元 `1034` は単体の合計、`1035` はダメージを与えた対象ごとの平均（端数切り捨て）。きゅうしょづきで「いきのねを とめた！」と表示された場合は発生元 `1070`、値 `0` で即死判定を照合する。通常の各発入力とは区別する。

## カメラ・WASM

ゲルニックのフルカメラを使用。総当たりは各ターンの戦闘処理を一度実行し、未知の row+4 を読む場合だけカメラ直前から全参加者×2仮説を分岐。兄弟間ではC位置・セレクタ状態・カメラ状態がすべて等しい場合だけ統合する。総当たりに幅制限はない。同じseedの複数の一致は1件。単一路のトレースは未確定行を読めない場合は停止する。

`branches/kira_ama_new_arugo/manifest.json` と `kira_ama/emulator.js` を出力。公開APIは `wasm_prepare_input`, `wasm_get_last_error`, `wasm_bruteforce_range`, `wasm_get_turn_processed`, `wasm_get_found_seeds`, `wasm_get_found_turn`, `wasm_get_input_turns`, `wasm_search_dump`。範囲は `[start,end)`。探索は全履歴に共通の手を試し、見える結果が分かれたら分岐候補を表示。`dumpTable` の `ehp` はキラーアーマー、`AB` は生存増援、`aD` は主人公の総ダメージ。戦術探索には予算があり、打ち切りは敗北を意味しない。ドロップ調整なし。

増援は中央寄せ前に配置し、主人公の通常攻撃は踏み込み後の座標を次の行動の配置判定に使う。増援配置と武器別の踏み込み距離は観測に基づく近似を含む。増援多数の長期戦、状態異常の組合せ、全スロットの再利用、特殊な会心・必殺チャージ等は完全一致未確認。フロント側の映像認識・辞書登録は別ブランチの作業。
