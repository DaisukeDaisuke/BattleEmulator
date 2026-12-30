# DQIX Battle Emulator

![DQIX Battle Emulator](./image/dark-card.svg#gh-dark-mode-only)
![DQIX Battle Emulator](./image/light-card.svg#gh-light-mode-only)

## Overview

日本版『ドラゴンクエストIX』の一人旅を対象にしたオープンソースプロジェクトです。戦闘処理の再現・乱数シードの特定・行動列の組合せ最適化を扱います

同じ戦闘エミュレータを使って向きの違う2つの問題を解きます

| 問題 | 固定するもの | 探すもの |
|---|---|---|
| シード照合 | プレイヤーが選んだ行動と画面に出た結果 | その戦闘を再現する初期シード |
| 戦術探索 | シードと実行済みの行動 | 主人公が生存して敵を倒すまでの行動列 |

戦闘ごとのC++実装をWebAssemblyにコンパイルしてブラウザで実行します。`Frontend` ブランチは各実装への共通の入口です

[戦闘再現の仕組み](#how-it-works) · [探索アルゴリズム](#optimization-algorithms) · [性能測定](#benchmark) · [既知の問題](#known-issues) · [開発への参加](#contribution)

## Try Online

[ブラウザ版](https://daisukedaisuke.github.io/BattleEmulator/) · [利用ガイド](./GUIDE.md)

## Supported Battles

公開版は **25ブランチ・34構成**。戦闘名はC++のソースへ、構成名はブラウザ版へリンクしています

| 戦闘・実装 | 公開構成 | 入力済みデモ |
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

[knight]: https://daisukedaisuke.github.io/BattleEmulator/?emu=reokonn_v6&offset=15&range=4&input=0+1+33+b+7+20+a14+16+h34+14+a58
[morag]: https://daisukedaisuke.github.io/BattleEmulator/?emu=isilyudaru_v6&offset=15&range=2&input=0+2+23+a16+10+a16+11+a16+11+a16+h32+y+11+a16
[panderm]: https://daisukedaisuke.github.io/BattleEmulator/?emu=bilyouma_v6&offset=15&range=2&input=0+5+45+a24+b+11+a25+12+13+a23+10+11

「全範囲」のデモは **位相絞り込みをOFF** にして検索します。公開中の構成とビルド元の対応は [emulators.json](https://daisukedaisuke.github.io/BattleEmulator/emulators.json) を参照してください

## How It Works

### 戦闘を再現するには何を記録するか

敵の行動選択・行動順・会心・回避・ダメージには戦闘用の疑似乱数列（Cテーブル）が使われます。初期値が同じでも行動ごとに乱数を使う回数が違います

たとえばゲルニック将軍戦の「さみだれづき」で、てっこうまじんAに合計46ダメージ、将軍に合計122ダメージを与えたとします。画面に出るのは **平均84** です。分母はヒット数ではなくダメージを受けた敵の数です

- 観測との照合には `(46 + 122) / 2 = 84` を使う
- 次のターンを計算するときはAのHPから46、将軍のHPから122を引く

画面の値をそのまま両者のHPから引くと照合には成功しても撃破のタイミングがずれます。エミュレータは内部の戦闘状態を更新したうえで画面に出る値を計算します

[表示値の計算と敵ごとのHP更新](https://github.com/DaisukeDaisuke/BattleEmulator/blob/gerunikku1_new_arugo/BattleEmulator.cpp#L1222-L1244) · [映像から観測列を作る処理](./public/vision_new.js)

### 48ビットの初期シードをどう絞るか

戦闘開始時に読むタイマーの下位16ビットと上位32ビットで初期シードは48ビット。戦闘中に進む[線形合同法の内部状態](https://github.com/DaisukeDaisuke/BattleEmulator/blob/bilyouma_new_arugo/lcg.h)は64ビットです

初期値は起動からの経過時間に沿って増えるので `2^48` 通りを列挙する必要はありません。DSのタイマーはクロックを64分周して進みます

```text
1秒の増分  = 33,513,982 / 64 = 523,655.96875 tick
検索の中心 = 入力時刻 − Offset
検索の幅   = Search range（秒）
```

[イシュダル戦の例][morag]は入力143秒・Offset 15秒・幅2秒。中心は128秒なので127秒と129秒をそれぞれtickに換算して切り捨てます

```text
[66,504,308, 67,551,619) → 1,047,311候補
```

[app.js](./public/app.js) が区間を分割し [各Web Worker](./public/worker.js) が担当範囲を照合します。最初の一致で止めず全員の一致件数を集計するのは同じ観測を再現する別のシードを見落とさないためです

### フレーム周期から得られるもう一つの制約

ゲームが同じフレーム内タイミングでタイマーを読むなら、2戦のシードの差はフレーム周期の整数倍に近づきます

```text
1フレーム = 355 × 263 × 6 = 560,190 クロック
周期 P    = 560,190 / 64 = 280,095 / 32 = 8,752.96875 tick
```

ここで `P` を8,753に丸めると32フレームごとに1 tickずれます。1,024フレームで初回の絞り込み幅の片側に相当する32 tickです。実装ではシードを32倍して周期を整数 `280095` のまま扱います

初回は各フレームの `k × P − 40` から±32 tickだけを調べます。**周期はハードウェアの定数から計算できても中心の−40と幅の32は観測に基づく設定値**です

同一起動で基準シード `S` を得た後は `S + k × P` の±24 tickを調べます。自動タイマーで戦闘間の経過時間も測れたときは推定フレームと前後1フレームを先に照合します。各±32 tickで計 `3 × 65 = 195` 候補です

| イシュダル戦の同一入力・4ワーカー | 照合候補数 | シード照合時間 | 一致したシード |
|---|---:|---:|---|
| 指定した2秒間の全範囲 | 1,047,311 | 39 ms | `0x3fdbb27` |
| 初回の位相帯のみ | 7,684 | 3 ms | `0x3fdbb27` |

候補は約1/136に減りました。一方で[病魔のデモ][panderm]のシード `0xa467660` は最寄りのフレーム境界から **+264.46875 tick** の位置にあります。初回の帯 `−72〜−8 tick` には入りません。これが位相内の一致を「推定」として全範囲での一意判定と区別する理由です

実装：[時刻から区間を作る処理](./public/app.js#L1437-L1480) · [前後3フレームの予測](./public/app.js#L1313-L1347) · [照合と再検索](./public/app.js#L1893-L2026)

## Optimization Algorithms

### 何を最小化するか

先攻で倒せば同じターン数でも敵の行動が1回減ります。ゴレオン戦で最初に比較するのはターン数ではなく行動イベント数 `BattleResult.position` です。同数なら装備変更が少ない手順を選びます

一方でガナサダイ第1形態は **倒した瞬間に主人公のHPが200以上かつMPが6以上** という[終了条件](https://github.com/DaisukeDaisuke/BattleEmulator/blob/ganasadai1_new_arugo/GanasadaiSearch.h#L39-L47)があります。残り1手で倒せてもHPが199ならその手順は採用されません。回復に必要な手数を先に引いてから残りの手で与えられるダメージを見積もります

以下は公開構成の `wasm_search_dump` から呼ばれる探索器です。戦闘名のリンク先は実装本体です。DFSは深さ優先探索、ビーム幅は各段階で次に残す候補数の上限を指します

### 乱数位置と回復資源をどこまで区別するか

| 戦闘 | 探索方式 | この戦闘での工夫 |
|---|---|---|
| [スライム戦](https://github.com/DaisukeDaisuke/BattleEmulator/blob/slime_new_arugo/main.cpp#L213-L297) | シード照合のみ | 主人公・イザヤール・敵3体の行動を再現。未確定のカメラ情報を使ったときだけ履歴を分岐 |
| [ブルドーガ](https://github.com/DaisukeDaisuke/BattleEmulator/blob/burudoga_v9_new_arugo/BurudogaSearch.cpp#L332-L482) | バケット式A* | 残り回復回数と手数から与ダメージの上限を逆算。撃破可能な最早ターンごとに候補をまとめて展開 |
| [なぞの黒騎士 Lv6・7](https://github.com/DaisukeDaisuke/BattleEmulator/blob/reokonn_lv8_new_arugo/ReokonnLv6Search.cpp) | パレート集合を使う層別探索 | 乱数位置とカメラ履歴が同じ候補でも、やくそうとホイミの残りを別々に比較 |
| [なぞの黒騎士 Lv8](https://github.com/DaisukeDaisuke/BattleEmulator/blob/reokonn_lv8_new_arugo/ReokonnSearch.cpp#L338-L374) | 乱数位置別の候補選択と局所探索 | 攻撃の先読み・残り回復量・装備変更などを別々に評価。勝利列の短い区間だけを開き直す |
| [妖女イシュダル][morag-search] | 複数評価のビーム探索 | 装備固定から開始。与ダメージ・残り資源・HPの閾値など選抜基準を切り替えて装備変更も探索 |
| [メタルスライム][metal-search] | 反復深化DFS | 追加0手から順に深くする。同一の戦闘・カメラ状態を十分な残り手数で調査済みなら再利用 |
| [病魔パンデルム][panderm-search] | 段階拡幅ビームと末尾の再探索 | 幅32から開始。必殺チャージやアクロバットスターの残りターンを評価し、与ダメージ重視の探索も挟む |
| [魔神ジャダーマ](https://github.com/DaisukeDaisuke/BattleEmulator/blob/zilyadama_new_arugo/ActionOptimizer.cpp#L98-L160) | 近似動的計画法とビーム探索 | 敵の行動ローテーション・乱数位置・カメラごとに枠を設けてHPとMPの異なる経路を残す |
| [ぬしさま 1](https://github.com/DaisukeDaisuke/BattleEmulator/blob/nusisama1_v2_new_arugo/ActionOptimizer.cpp#L340-L383) | 資源別ビームと近傍探索 | バギを使う探索と使わない探索を分離。勝利列のうち最大3手を差し替えて再評価 |

### 勝ち筋を先に見つけてから探索範囲を削る

| 戦闘 | 探索方式 | この戦闘での工夫 |
|---|---|---|
| [石の番人](https://github.com/DaisukeDaisuke/BattleEmulator/blob/isinobanninn/IsinobanninnSearch.cpp#L325-L425) | 幅512のビーム → 反復深化DFS | 攻撃力上昇・テンション・残り手数ごとにダメージ上限を計算。上限でも敵HPに届かない枝を除外 |
| [妖毒虫ズオー](https://github.com/DaisukeDaisuke/BattleEmulator/blob/zuo_v2_new_arugo/ZuoSearch.cpp#L610-L639) | 装備別ビーム → DFS | 装備固定での勝利を基準に、変更回数の多い枝を調べるために必要な短縮量を設定 |
| [アノン](https://github.com/DaisukeDaisuke/BattleEmulator/blob/anonn_new_arugo/AnonnSearch.cpp#L518-L551) | ビーム・最良優先探索・上限付きDFS | 幅512で勝てなければ重み付き最良優先探索と幅4,096を試す。残り時間は手数を制限した探索に使う |
| [呪幻師シャルマナ](https://github.com/DaisukeDaisuke/BattleEmulator/blob/silyarumana_new_arugo/SilyarumanaSearch.cpp) | 段階拡幅ビーム → 再帰探索 | 幅256から最大65,536まで拡大。勝利列が見つかると残り時間で初期状態からより短い経路を探す |
| [魔教師エルシオン](https://github.com/DaisukeDaisuke/BattleEmulator/blob/erusionn_new_arugo/ErusionnSearch.cpp#L623-L645) | 幅512のビーム → 既訪問表付きDFS | 装備変更回数を制限して先に探索。制限で落とした枝を再び開いて大幅な短縮を探す |
| [大怪像ガドンゴ](https://github.com/DaisukeDaisuke/BattleEmulator/blob/gadonnko_new_arugo/GadonnkoSearch.cpp#L528-L553) | 装備別ビームと末尾の再探索 | 攻撃強化とテンション別に候補を確保。勝利列の末尾3〜7手を探索し直す |
| [グレイナル](https://github.com/DaisukeDaisuke/BattleEmulator/blob/gureinaru_new_arugo/ActionOptimizer.cpp#L159-L345) | Enhanced A* | 累積コストと残りコストの推定値を使い、ヒープから次の展開候補を選ぶ。WASMの反復上限は8,000 |
| [ゴレオン将軍][goreon-search] | ビーム → 分枝限定探索 | 勝利列のイベント数から改善に使える残り手数を求める。槍・MP・まほうのせいすいを考慮して枝刈り |
| [ギュメイ将軍 初戦・再戦](https://github.com/DaisukeDaisuke/BattleEmulator/blob/gilyumei2_new_arugo/GilyumeiSearch.cpp#L529-L559) | 交互拡幅ビーム → 反復深化 | 同じ幅で装備固定と変更ありを交互に実行。敵が2回行動するため残り `d` ターンの最小イベント数は `3(d−1)+1` |

### 連戦・増援・観測できない状態をどう扱うか

| 戦闘 | 探索方式 | この戦闘での工夫 |
|---|---|---|
| [ゲルニック将軍][gernick] | ビーム・最良優先探索・局所探索 | カメラ履歴の候補を保持。観測だけで区別できない間は各候補で共通に選べる次の一手を提示 |
| [暗黒皇帝ガナサダイ 1](https://github.com/DaisukeDaisuke/BattleEmulator/blob/ganasadai1_new_arugo/GanasadaiSearch.cpp#L400-L480) | 大ダメージを狙う手順の列挙 → ビーム | 撃破時のHPとMPを確保しながら「ためる」「すてみ」「さみだれづき」の順序を探索 |
| [暗黒皇帝ガナサダイ 2](https://github.com/DaisukeDaisuke/BattleEmulator/blob/ganasadai2_new_arugo/Ganasadai2Search.cpp#L340-L381) | 層別ビーム | 敵のローテーションと乱数位置ごとに代表を残す探索と、状態が一致した候補だけを統合する探索を交互に使う |
| [キラーアーマー](https://github.com/DaisukeDaisuke/BattleEmulator/blob/kira_ama_new_arugo/KiraSearch.inc#L441-L565) | AND/OR探索 | 行動の選択はOR、観測結果の分岐はAND。増援を含む各分岐を再生し、最もコストが高い分岐から改善 |
| [堕天使エルギオス 1](https://github.com/DaisukeDaisuke/BattleEmulator/blob/erugiosu1_new_arugo/Erugiosu1Search.cpp#L549-L578) | 3種類の評価による拡幅ビーム | 与ダメージ・ためる・攻撃準備の評価を切り替えた後、撃破に必要な手数を短い側から試す |
| [闇竜バルボロス](https://github.com/DaisukeDaisuke/BattleEmulator/blob/baruborosu_new_arugo/BaruborosuSearch.cpp#L467-L487) | 目的別の多段ビーム | 生存重視で開始。装備固定と変更ありを比較し、テンションをいつ消費するかを評価 |
| [堕天使エルギオス 2・gouketu](https://github.com/DaisukeDaisuke/BattleEmulator/blob/erugiosu_new_arugo/ErugiosuSearch.cpp#L667-L723) | 装備別ビーム・末尾修復・乱数位置別探索 | 装備変更を抑える探索と広く候補を取る探索を併用。最後にカーソル移動を比較 |
| [堕天使エルギオス 2・super](https://github.com/DaisukeDaisuke/BattleEmulator/blob/erugiosu_new_arugo/main.cpp#L363-L484) | Enhanced A*を6回実行 | 同じ初期状態にコスト表A・B・C・D・F・Gを適用。各結果を再生して比較 |
| [ぬしさま 2](https://github.com/DaisukeDaisuke/BattleEmulator/blob/nusisama2_new_arugo/NusisamaSearch.cpp) | 生存重視の拡幅ビーム | テンション5段階と攻撃強化の有無で10組に分けて枠を確保。回復で敵HPを削れない手も残す |

### なぞの黒騎士戦で防御するために剣を外す理由

Lv8の主人公は剣を持つと攻撃力57、素手では28です。攻撃しないターンでもこの差が効きます

[防御の内部処理](https://github.com/DaisukeDaisuke/BattleEmulator/blob/reokonn_lv8_new_arugo/ReokonnSearch.cpp#L164-L175)には自分の守備力を相手にしたダメージ計算があります。素手にするとここで消費する乱数が1個減る経路があります。次のターンで剣を持ち直せば攻撃力は57に戻りますが乱数位置の差は残ります

現在のHPと次に使う武器だけを見てこの2経路をまとめると、以降の行動順や会心判定が違う経路を捨てることになります

### ビーム探索で何を捨てずに残すか

直近の与ダメージだけで上位を残すと乱数列の似た位置にいる候補が枠を占めます。今は敵のHPを削れていなくても次の攻撃が会心になる経路まで捨ててしまいます

[病魔戦の実装][panderm-search]は乱数位置・必殺チャージ・アクロバットスター・眠りなどで候補をグループ化します。上位を選ぶためのグループ分けと重複状態の削除は別の処理です。後者ではハッシュ値が一致しても戦闘状態を比較してから削除します

勝利候補が出たら探索途中の状態を使わず実行済みのコマンドも含めて戦闘開始から再生します。最終状態と装備変更回数が一致した列を採用します

[panderm-search]: https://github.com/DaisukeDaisuke/BattleEmulator/blob/bilyouma_new_arugo/BilyoumaSearch.cpp
[morag-search]: https://github.com/DaisukeDaisuke/BattleEmulator/blob/yo2_lv5_algorithm_v4/Yo2Search.h
[goreon-search]: https://github.com/DaisukeDaisuke/BattleEmulator/blob/goreonn_new_arugo/GoreonnSearch.cpp
[metal-search]: https://github.com/DaisukeDaisuke/BattleEmulator/blob/metaru_new_arugo/Search.cpp
[gernick]: https://github.com/DaisukeDaisuke/BattleEmulator/blob/gerunikku1_new_arugo/GerunikkuSearch.cpp#L914-L989

## Benchmark

各ブランチから1構成を選んで **100万個の初期シードを照合する時間** を測定しました。勝利までの行動列を探す時間は別です

- Core i7-14700F / Ubuntu VM / Chrome Headless 161 / 公開版WASM `52686110500-1` / 1 Web Worker
- 位相絞り込みなしで `[94,000,000, 95,000,000)` を走査。初期化後に1回実行してから5回の中央値を採用
- 計測対象は `wasm_bruteforce_range`。モジュール取得・入力解析・戦術探索・描画を除外
- 処理速度は `wasm_get_turn_processed()` の値を照合時間で割ったもの。単位は **万ターン/秒**

観測と食い違った候補は途中で打ち切ります。たとえばアノン戦は100万候補に対して1,171,949ターンを処理しました。候補数を時間で割った値とは一致しません

| 戦闘 | 計測した構成 | 100万候補の照合 | 万ターン/秒 |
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

## Known Issues

### シードが一意でも次のターンが一意とは限らない

戦闘中のカメラ処理も乱数を消費します。画面上の行動とダメージが同じでもカメラの内部状態が違えば次に使う乱数位置が分かれます

[ゲルニック戦][gernick]では観測と一致した履歴のうち先頭の候補を本線にして先を読みます。複数の候補に共通する一手を選べても、その先で全候補に勝てるとは限りません。行動順やダメージが分かれたところで実測値を追加して探索し直します

[キラーアーマー戦](https://github.com/DaisukeDaisuke/BattleEmulator/blob/kira_ama_new_arugo/KiraSearch.inc#L464-L519)は異なる方針です。画面で区別できる結果ごとに続きの手順を持ち、すべての枝で勝てたときに初めてその戦術を採用します

### 戦闘ごとの再現範囲

- [キラーアーマー戦](https://github.com/DaisukeDaisuke/BattleEmulator/tree/kira_ama_new_arugo) は増援の配置と武器別の踏み込み距離に観測から求めた近似を使用
- [メタルスライム戦](https://github.com/DaisukeDaisuke/BattleEmulator/tree/metaru_new_arugo) は1対1が対象。主人公の「にげる」は失敗して戦闘が続く経路だけを再現
- 制限時間や展開数の上限で打ち切った探索では勝ち筋の未発見と敗北を区別する必要があります。再生で確認できるのは勝利の成立であり最短性は別の問題です

## Contribution

実機との差を報告するときは **最初に予測と異なった行動** が手がかりになります。戦闘名・構成・入力・予測値・実測値を [Issues](https://github.com/DaisukeDaisuke/BattleEmulator/issues) に添えてください。シードメモの共有URLから検索条件を復元できます

| 調べたい箇所 | 入口 |
|---|---|
| タイマー・候補区間・検索の振り分け | [public/app.js](./public/app.js) · [public/worker.js](./public/worker.js) |
| 映像からの行動認識・観測列への変換 | [public/vision.js](./public/vision.js) · [public/vision_new.js](./public/vision_new.js) |
| 敵の行動・ダメージ・乱数消費・探索 | [各戦闘のC++ブランチ](#supported-battles) |
| WASMのビルドと公開 | [GitHub Actions](./.github/workflows/webassembly.yml) · [マニフェストの統合](./tools/merge_manifests.py) |

### Open problems

- カメラ状態が異なる複数の候補を少ない追加観測で区別できるコマンドの選択
- 撃破に必要な行動数の下限を改善して最短性を確認できる戦闘を増やすこと
- 実機の起動条件ごとに位相の分布を測定して固定の位相帯から外れる条件を切り分けること

## Q&A

### なぜ戦闘ごとにブランチを分けるのか？

敵の行動パターンだけでなく初期ステータス・使用できる技・観測できる情報・探索の評価基準が違います。戦闘別にコンパイルするとこれらを定数として扱えます

代わりに共通処理の修正は各ブランチへ個別に反映する必要があります。フロントエンドは戦闘ルールを持たず各ビルドのWASM関数を呼び出します

### なぜシード照合と戦術探索で乱数の扱いを変えるのか？

照合では大量のシードを一度ずつ試します。最初のダメージで不一致になる候補に対して戦闘終了までの乱数列を作るのは無駄です

戦術探索では同じシードから多数の行動列を試すため同じ位置の乱数を何度も使います。[病魔戦の乱数生成器](https://github.com/DaisukeDaisuke/BattleEmulator/blob/bilyouma_new_arugo/lcg.cpp) は前者で必要な位置まで進める方式を、後者で乱数列を事前計算して共有する方式を使い分けます

### 旧版で不採用だったビーム探索をなぜ今は使うのか？

旧版の比較対象は序盤5ターンの全探索とビーム探索を組み合わせたv7とA*系のv6です。現行の病魔戦は評価基準や探索幅を変えて繰り返し探索し、見つかった勝利列の末尾も探索し直します

[ゴレオン戦][goreon-search]ではビーム探索を途中で切り上げて別の探索に移ります。早い段階で勝ち筋が1本あれば、残り時間をそれより短い経路だけに使えます。ここでのビーム探索の役割は後段の枝刈りに使う上限を得ることです

### なぜ機械学習で次の行動を予測しないのか？

戦闘状態と乱数位置が決まれば候補のコマンドを実行して結果を比較できます。学習用の正解手順がなくても探索で見つけた行動列を同じ初期状態から再生して勝敗を検証できます

### なぜ4人パーティーにそのまま拡張できないのか？

仲間のAIによる行動選択に加えて回復や連携時のカメラ切り替えも再現する必要があります。カメラを選ぶ条件のすべてが戦闘乱数列から読み取れるわけではありません。敵が複数いる戦闘への対応と味方4人の行動を再現することは別の課題です

## Disclaimer

本プロジェクトはゲームのROMやセーブデータを配布しません

[ゲームデータの取り扱いに関する方針（日本語）](https://www.dropbox.com/scl/fi/ljf4ij06fux9s2527dnyp/DQ9_BattleEmu_Readme.txt?rlkey=o5xmzegriye8krmni3ma7zg82&st=1x0aowuh&dl=0) · [RTAのCTable部門規定](https://www.speedrun.com/ja-JP/dq9?h=Any_Hero_Only-Japanese-Console-yes&x=q25p44gd-0nwgp5r8.1dk6kj4l-rn1gpw1n.qyz7zz41-ylq4dpvn.lx5wxzr1)
