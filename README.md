# ぬしさま2（nusisama2_v2_new_arugo）

`~/2222/nusisama2.dst` 専用。主人公 HP314・MP171・攻撃206・守備281・素早さ196、初期武器はうみなりの杖。敵は ID347、HP3520・MP50、通常攻撃(1)・痛恨(6)・つなみ(69)・なぎはらい(70)の2回行動。旧版 `nusisama2_new_arugo` の戦闘・探索をベースにし、カメラは `gerunikku1_new_arugo` の fast runtime を2人用に移植した。旧版の探索レポート等は当時の条件での記録。

```sh
cmake -S . -B /tmp/nusi-build -DCMAKE_BUILD_TYPE=Release
cmake --build /tmp/nusi-build -j2
/tmp/nusi-build/nusisama2 --search SEED 1000 6 30 131106
/tmp/nusi-build/nusisama2 --trace-main-sequence SEED 0 30 131106
```

`SEED` は数値に置き換える。行動の下位16ビットが技。上位は下記1種類のみを指定し、指定なしは持ち替えなし。槍技(34,44,45)は省略時も必ず槍に持ち替える。別の武器を指定した槍技は不可。

|加算値|武器|攻撃|
|---:|---|---:|
|65536|素手|181|
|131072|いなずまのやり|326|
|262144|ガナンのおうしゃく|251|
|524288|うみなりの杖|206|

主な味方技：攻撃25、ホイミ26、ぼうぎょ27、スカラ30、ミラーシールド31、ベホイム32、すてみ33、さみだれづき34（槍込み131106）、ベホイミ36、ベホマ37、大ぼうぎょ38、しっぷうづき44、特やくそう50、ゴスペルソング52、逃げる53、ためる62、バーハ63、フバーハ71。

`~/tmp/eru` の `./batch.py --boss nusisama2 --count 2 -j 2` で v10 上の初期武器を確認し、装備変更は `battle_command_mcp (2).js` の `confirmWeaponCore` を通す。OCRの技IDと入力済み装備を区別して照合する。

---

## dq9BattleEmulatorCollection.cpp

dq9のRTA用バトルエミュレーター  


## how to build
Please build with [jetBrains clion](https://www.jetbrains.com/ja-jp/clion/) using cmake, ninja, or mingw.  
[jetBrains clion](https://www.jetbrains.com/ja-jp/clion/)のデフォルト設定(mingw)向けで作られています。なのでclionとかいうペイウォールさえ突破できればビルドできます。  

[稀に不安定なバージョンを無料で使えたりする](https://www.jetbrains.com/ja-jp/clion/nextversion/)ので、それでビルドするのはありかもしれません。ストレージめっちゃ食うけど

## branches
ブランチ紹介

### yo2
イシュダルの旅芸人レベル11 一人旅RTA装備用バトルエミュです。このブランチは最新のバグパッチが適応されています。  
デフォルトで総当たりモードになってたりなかったりします。総当たりモードにするには、debug.hのフラグを全て折ってください。   
i7 6700kでは総当たり(+-1.5秒)に0.3秒かかります。最新のcpuだと0.15秒程度しかかからないらしいです(最適化で爆速化に成功した)  

#### 引数解説
```
0 3 48 18 10 9 18 10 17 17 18 10 h 
```

- 1個目: X時間 (戦闘開始時の画面がひねるエフェクトが発生した時のリアルタイムタイマー、ライブスピリットとの誤差-15秒+-1秒想定です。)  
- 2個目: Y分  
- 3個目: Z秒  
- 4個目以降: ダメージ値。0ダメージの場合入力せず、ホイミはhです。

※2時間15分を越えるとバグって絶対に特定できない仕様があります。どちらかというとバグですが、あんまり影響ないのであえて放置します。  


### Q
VS版を実行しようとすると`VCRUNTIME140.dll`がなんちゃらって言われて動かないんだけど

### A
これを入れてください。virtual studio 22(MsBuild)でビルドしたc++実行可能バイナリはこれないと動きません。
mingw版(非公開)を実行する場合不要です。
```
https://aka.ms/vs/17/release/vc_redist.x64.exe
```


https://github.com/DaisukeDaisuke/dq9BattleEmulatorCollection.cpp/tree/yo2


### buru_BruteForce

ブルドーガのバトルエミュレーターです。yo2では修正されたバグを何個か抱えてますが、動作に問題ないので放置してます。  
レベル1討伐とかで役に立つのに完全にリアルタイムタイマーとの誤差特定用になってます。  

https://github.com/DaisukeDaisuke/dq9BattleEmulatorCollection.cpp/tree/buru_BruteForce


### 追加要件

- 許可なく自作発言禁止(自作発言は一部の人のみ許可しています)
- これを使用したことによる実行したコンピーターやds、またはバグなどのミスによる不利益、損傷、または意図した通りに動作するかどうかについては一切保証せず、現状のままでの提供になります。これはバグ報告を制限するものではなく、自由にissueで報告することができます。
  - また、mingw版は悪意のあるプログラムと誤検知されるため配布する予定はありません。フォークしてvs版をGithub Actionsでビルドするか、クローンしてclionを使って各自でビルドしてください。
  - exeをVenusTotalにかけるなど、万全を期していますが、vs版や、mingw版(非公開)を実行した場合、プログラムに悪意のあるプログラムが混じっている可能性があることに同意することとします。
