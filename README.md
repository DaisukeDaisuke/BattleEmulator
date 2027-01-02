# バラモス Lv1 — barabosu_new_arugo

日本版 `バラモス.dst` の1対1専用。初期値は主人公 HP312/314・MP155/171・攻326・守298・速196（槍20513固定）、バラモス種族502 HP6500・攻400・守400・速200。

- `BattleEmulator.cpp` は行動選択と実行順、`HeroActions.cpp` / `EnemyActions.cpp` は技本体。ぬしさま2等の技を移植し、行動ごとの共通処理をまとめた。
- `camera.cpp` と `camera/` はゲルニック1のフルカメラを2人の初期配置・装備・行動IDに対応させたもの。照合と探索で同じ状態遷移を使う。
- `main.cpp` は Frontend のグループ入力 `敵ID列-味方ID列-表示ダメージ列-ダメージ元ID列-` を受け付ける。ダメージ元は省略可。`BaramosSearch.cpp` は制限時間内に探索し、初期状態から再生して勝利した手順のみを返す。

## コマンド

```sh
cmake -S . -B /tmp/baramos-native -DCMAKE_BUILD_TYPE=Release
cmake --build /tmp/baramos-native -j 4
/tmp/baramos-native/barabosu 0x21f58a0000 0x21f58a9000 '9 72 1-31 30-56 135 124-9 72 1-'
```

範囲は下限を含み上限を含まない。Emscripten では `bash webassembly/build.sh --output /tmp/baramos-web`。このブランチの `webassembly/baramos-ocr.js` を Frontend の `vision_new.js` の後、`vision.js` の前に読み込む。Frontend ブランチ自体の変更は不要。自動テスト君では同じファイルを自動登録する。

```sh
cd ~/dqix-battleemulator-debug
./run100.sh --worktrees ~/BattleEmulator-lcg --seed 0x1234 --count 10 barabosu
```

## 行動ID

- 主人公：25 通常攻撃、26 ホイミ、27 ぼうぎょ、30 スカラ、31 ミラーシールド、32 ベホイム、33 すてみ、34 さみだれづき、36 ベホイミ、37 ベホマ、38 大ぼうぎょ、44 しっぷうづき、45 一閃づき、52 ゴスペルソング、62 ためる、63 バーハ、71 フバーハ。
- 敵：1 通常攻撃、6 痛恨の一撃、9 メラゾーマ、72 イオナズン、73 しゃくねつ。21 はみとれによる行動不能。16 いてつくはどうは処理・認識のみで、Lv1 の選択対象外。
- JPN `func_0208a370` / `func_0208a03c`、`LegacyBossMapData::CanUseLevelUpMove` に従い、6枠の重みは 68/58/48/38/27/17、同一ターンの重複禁止マスクは `0x3e`。Lv8未満の波動枠は下位番号の使用可能な枠へ戻る。

## 残課題

自動テスト君 `--seed 0x1234 --first 1` では9ターン目（ミラーシールド→イオナズン→メラゾーマ）終了時、HPは一致するが乱数消費が実測380・BE379。次ターンに行動数の差が出る。カメラを含むターン末の判定は要調査。第2試行は初手痛恨で死亡し、1ターンの観測だけではシードが複数残る。第3試行は20ターンで勝利し、最終メニューまで一致。
