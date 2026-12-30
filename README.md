# DQIX Solo Travel Battle Emulator

**ドラクエ9 一人旅RTA｜実機の戦闘映像からボス撃破までのコマンドをブラウザで自動探索**

[▶ 今すぐオンラインで試す](https://daisukedaisuke.github.io/BattleEmulator/?emu=isilyudaru_v6&offset=15&range=2&input=0+2+23+a16+10+a16+11+a16+11+a16+h32+y+11+a16) · [戦闘を選ぶ](https://daisukedaisuke.github.io/BattleEmulator/) · [全25ブランチのベンチマーク](#benchmark)

| 対応状況 | シード照合速度 | 100万候補の照合時間 |
|:---:|:---:|:---:|
| **25ブランチ / 34構成** | **最大2,355万ターン/秒** | **42.8〜424.3 ms** |

日本版向け · C++ / WebAssembly · 速度はブラウザの1ワーカーで実測

## もう一発攻めてもホイミは間に合う？

敵が次に使う技も、どちらが先に動くかも戦術表で確認できます

- **映像認識** — OBS仮想カメラから戦闘メッセージとダメージを読み取り
- **シード特定** — 戦闘BGMの開始時刻と観測した行動から戦闘乱数の初期値を検索
- **戦術探索** — 攻撃・回復・装備変更を組み合わせて撃破までのコマンドと双方のHP推移を表示

実機のメモリ読み取りは不要です。戦闘の再現も戦術の探索も手元のCPUで動きます

## Try Online!

インストール不要　実機やカメラがなくても試せます

1. [入力済みのイシュダル戦を開く](https://daisukedaisuke.github.io/BattleEmulator/?emu=isilyudaru_v6&offset=15&range=2&input=0+2+23+a16+10+a16+11+a16+11+a16+h32+y+11+a16)
2. **検索開始** を押す
3. **出力** の `sp` 列で次のコマンドを確認　`eAct1` が敵の行動　`aD` と `eD1` が双方のダメージ

この例では約1秒の戦術探索で **撃破まで18ターン分** のコマンドが見つかります

```text
ヒャド → ヒャド → こうげき → ホイミ → 行動不能 → こうげき → …
```

### 100万件の候補をどうやって絞る？

| 同じ入力で試す | 照合したシード候補 | シード検索の実測 |
|---|---:|---:|
| 位相絞り込み ON | 7,684件 | 3 ms |
| 位相絞り込み OFF | 1,047,311件 | 39 ms |

実機のフレーム周期を利用するとこの例で調べる候補は約 **1/136** に減ります

位相絞り込みをOFFにしてもう一度 **検索開始** を押すと `全範囲で一意 (1)` に変わります

どちらもシードは `0x3fdbb27`　上の表は戦術探索を除いた4ワーカーでの実測です

### ほかの戦闘でも試す

次の2例は **位相絞り込みをOFF** にして検索してください

| 入力済みデモ | シード | 出力の見どころ |
|---|---|---|
| [なぞの黒騎士](https://daisukedaisuke.github.io/BattleEmulator/?emu=reokonn_v6&offset=15&range=4&input=0+1+33+b+7+20+a14+16+h34+14+a58) | `0x261c50e` | 5ターン目はお互いに回復 → 6ターン目の攻撃で54ダメージ |
| [病魔パンデルム](https://daisukedaisuke.github.io/BattleEmulator/?emu=bilyouma_v6&offset=15&range=2&input=0+5+45+a24+b+11+a25+12+13+a23+10+11) | `0xa467660` | 5ターン目に22ダメージを2回受けて残りHP13 → 6ターン目にアクロバットスター |

## RTA中に使うなら

| やりたいこと | 操作 |
|---|---|
| 戦闘開始の瞬間を拾いたい | 自動タイマーを開始 → 戦闘BGMが鳴った瞬間に「現在時刻を使用」　音声入力での自動検出にも対応 |
| コマンド操作に集中したい | OBS仮想カメラを「映像認識コンソール」に接続 → 「認識済みアクション」で行動とダメージを確認 |
| レベルや装備の候補をまとめて調べたい | 複数構成のある戦闘で「自動（全構成）」を選択 |
| まだ候補が複数ある | 次の行動とダメージを追記 → `Space` で再検索　戦術まで出すなら `Enter` |
| 走り終わってから同じ戦闘を検討したい | 「シードメモ」→「URLコピー」で入力と検索条件を共有　CSV・Markdownにも対応 |

[一人旅RTAチャートと手入力の解説](https://note.com/zeppeki0711/n/neac461916cc8) · [CTable部門のルール](https://www.speedrun.com/ja-JP/dq9?h=Any_Hero_Only-Japanese-Console-yes&x=q25p44gd-0nwgp5r8.1dk6kj4l-rn1gpw1n.qyz7zz41-ylq4dpvn.lx5wxzr1)

## Benchmark

**ブラウザの1ワーカーで毎秒236万〜2,355万ターン**

100万件のシード候補をブルドーガなら **42.8 ms**　ゲルニック将軍とお供2体なら **295.0 ms** で照合

戦闘名をクリックすると計測に使った構成が開きます

| 戦闘 | 計測した構成 | 100万候補の照合 | 万ターン/秒 |
|---|---|---:|---:|
| [スライム戦](https://daisukedaisuke.github.io/BattleEmulator/?emu=slime) | `slime` | 424.3 ms | 236 |
| [ブルドーガ](https://daisukedaisuke.github.io/BattleEmulator/?emu=burudoga_lv2_tate_soldier) | `burudoga_lv2_tate_soldier` | 42.8 ms | 2,355 |
| [なぞの黒騎士](https://daisukedaisuke.github.io/BattleEmulator/?emu=reokonn_v6) | `reokonn_v6` | 50.6 ms | 1,976 |
| [妖女イシュダル](https://daisukedaisuke.github.io/BattleEmulator/?emu=isilyudaru_v6) | `isilyudaru_v6` | 57.4 ms | 1,900 |
| [メタルスライム](https://daisukedaisuke.github.io/BattleEmulator/?emu=metaru) | `metaru` | 115.6 ms | 881 |
| [病魔パンデルム](https://daisukedaisuke.github.io/BattleEmulator/?emu=bilyouma_v6) | `bilyouma_v6` | 70.3 ms | 1,422 |
| [魔神ジャダーマ](https://daisukedaisuke.github.io/BattleEmulator/?emu=zilyadama_v6_tamahane) | `zilyadama_v6_tamahane` | 43.3 ms | 2,310 |
| [ぬしさま 1](https://daisukedaisuke.github.io/BattleEmulator/?emu=nusisama1_v6_tamahane) | `nusisama1_v6_tamahane` | 50.1 ms | 1,998 |
| [石の番人](https://daisukedaisuke.github.io/BattleEmulator/?emu=isinobannninn_v6) | `isinobannninn_v6` | 117.0 ms | 930 |
| [妖毒虫ズオー](https://daisukedaisuke.github.io/BattleEmulator/?emu=zuo_v6) | `zuo_v6` | 91.7 ms | 1,123 |
| [アノン](https://daisukedaisuke.github.io/BattleEmulator/?emu=anonn_v6) | `anonn_v6` | 97.8 ms | 1,198 |
| [呪幻師シャルマナ](https://daisukedaisuke.github.io/BattleEmulator/?emu=silyarumana_v6) | `silyarumana_v6` | 95.3 ms | 1,051 |
| [魔教師エルシオン](https://daisukedaisuke.github.io/BattleEmulator/?emu=erusionn_v6) | `erusionn_v6` | 106.7 ms | 937 |
| [大怪像ガドンゴ](https://daisukedaisuke.github.io/BattleEmulator/?emu=gadonngo_v6) | `gadonngo_v6` | 91.1 ms | 1,184 |
| [グレイナル](https://daisukedaisuke.github.io/BattleEmulator/?emu=gureinaru_v6) | `gureinaru_v6` | 74.0 ms | 1,351 |
| [ゴレオン将軍](https://daisukedaisuke.github.io/BattleEmulator/?emu=goreonn_v6) | `goreonn_v6` | 97.8 ms | 1,032 |
| [ゲルニック将軍](https://daisukedaisuke.github.io/BattleEmulator/?emu=gerunikku1_gouketu) | `gerunikku1_gouketu` | 295.0 ms | 339 |
| [ギュメイ将軍 1](https://daisukedaisuke.github.io/BattleEmulator/?emu=gilyumei1_v6) | `gilyumei1_v6` | 50.4 ms | 1,984 |
| [暗黒皇帝ガナサダイ 1](https://daisukedaisuke.github.io/BattleEmulator/?emu=ganasadai1_gouketu) | `ganasadai1_gouketu` | 49.5 ms | 2,021 |
| [暗黒皇帝ガナサダイ 2](https://daisukedaisuke.github.io/BattleEmulator/?emu=ganasadai2_gouketu) | `ganasadai2_gouketu` | 86.7 ms | 1,153 |
| [キラーアーマー](https://daisukedaisuke.github.io/BattleEmulator/?emu=kira_ama) | `kira_ama` | 190.2 ms | 526 |
| [堕天使エルギオス 1](https://daisukedaisuke.github.io/BattleEmulator/?emu=erugiosu_1_gouketu) | `erugiosu_1_gouketu` | 57.2 ms | 1,748 |
| [闇竜バルボロス](https://daisukedaisuke.github.io/BattleEmulator/?emu=baruborosu_gouketu) | `baruborosu_gouketu` | 86.4 ms | 1,157 |
| [堕天使エルギオス 2](https://daisukedaisuke.github.io/BattleEmulator/?emu=erugiosu_gouketu) | `erugiosu_gouketu` | 78.8 ms | 1,269 |
| [ぬしさま 2](https://daisukedaisuke.github.io/BattleEmulator/?emu=nusisama2_v6) | `nusisama2_v6` | 73.8 ms | 1,355 |

### 計測条件

- Core i7-14700F / Ubuntu VM / Chrome Headless 161 / 公開版WASM `52686110500-1`
- 各ブランチから1構成を選択　主人公の入力はメタルスライム戦のみ2手で他は1手
- 位相絞り込みなしで `[94,000,000, 95,000,000)` を走査　予熱1回のあと5回の中央値
- **シード照合のみ** を計測　ダウンロード・初期化・戦術探索は含みません

候補が入力と食い違った時点でその戦闘の再現を打ち切ります　何ターン目まで一致するかで同じ100万候補でも処理するターン数が変わります

## Q&A

### コマンドを間違えたら？

実際に選んだ行動とダメージを入力して `Enter` で続きから再探索

### シードが見つからないときは？

1. レベル・装備・行動順・ダメージを実機と照合
2. 「0件のとき全範囲で再検索」をONにして **検索開始**

### 戦術表に出るのはどの手順？

制限時間内に見つけた勝ち筋を表示します。スライム戦はシード照合専用です

### 25ブランチと34構成の違いは？

なぞの黒騎士ならLv6・Lv7・Lv8　同じブランチからレベルや装備ごとに複数のWASMをビルドできます

[Frontend](./public/) が担当するのは入力・映像認識・並列検索・結果表示　戦闘ごとのC++実装は別ブランチで管理しています

[全構成とビルド元の一覧](https://daisukedaisuke.github.io/BattleEmulator/emulators.json) · [ビルドと公開の仕組み](./.github/workflows/webassembly.yml) · [病魔パンデルムのC++実装](https://github.com/DaisukeDaisuke/BattleEmulator/tree/bilyouma_new_arugo)
