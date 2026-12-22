# POLARITY SHIFT

**自機と同じ色の弾は吸収し、違う色の弾は避ける。**

[![CI](https://github.com/DeerXC/POLARITY-SHIFT/actions/workflows/ci.yml/badge.svg)](https://github.com/DeerXC/POLARITY-SHIFT/actions/workflows/ci.yml)

[English](README.md) | [简体中文](README.zh-CN.md) | 日本語

![タイトル画面](docs/title.jpg)

| | |
|---|---|
| ![第3ウェーブ](docs/wave.jpg) | ![ボス第2フェーズ](docs/boss.jpg) |

C++20、Direct3D 11、XAudio2 でゼロから作った 2D 横スクロールシューティングです。C++ のコードは約 37,000 行で、ゲームエンジンは使っていません。外部のコードは `stb_vorbis`（パブリックドメイン）だけです。

## ゲーム内容

自機は**赤か青**で、`C` キーで切り替えます。**同じ色の弾は吸収**してエネルギーに変わり、違う色の弾に当たるとダメージを受けます。被弾の直前に切り替えると**ジャスト切替**になり、一瞬のスローモーションとともにボーナスのエネルギーとスコアが入ります。エネルギーが満タンになると、装甲を破る**貫通ビーム**を撃てます。

色は攻撃にも関わります。大型の敵には反対の色のショットが 50% 多くダメージを与えますが、その色でいる間は敵の弾を吸収できません。大型の敵を撃墜すると、画面上にある同じ色の弾がエネルギーに変わります。

1 回のプレイは 5 つのウェーブと、3 フェーズのボス（裁定者 / ARBITER）で構成されます。ウェーブ 2〜4 にはそれぞれ 3 種類の編隊があり、プレイごとにランダムで選ばれます。これらのウェーブの途中では 2 台の発射装置が現れ、画面全体をふさぐ弾の壁を撃ち出します。壁と同じ色に切り替えれば通り抜けられます。

ウェーブが終わるたびに、3 つのモジュールから 1 つを選びます。モジュールは全 15 種類で、組み合わせによるシナジーもあります。エリートを撃墜すると小さな強化が手に入ります。プレイで貯めたシャードは、ハンガーで恒久的なアンロックに使えます。ボスだけを練習するモードもあります。ゲームは日本語、中国語、英語に対応しています。

| 操作 | キー |
|---|---|
| 移動 | `W` `A` `S` `D` / 矢印キー / マウス |
| ショット | `Space` |
| 極性の切り替え | `C` |
| 貫通ビーム | `V` |
| タクティクス | `Shift` |

キー、マウス、ゲームパッドのボタンは設定で変更できます。

## 技術的なポイント

- **自作レンダラー（Direct3D 11）。** バッチ処理する 2D レンダラーで、プリマルチプライドアルファ、HDR のシーンバッファとデュアルフィルターのブルームを備え、どんな画面比率でもゲーム領域は 16:9 を保ちます。
- **オーディオエンジン（XAudio2）。** 4 本のバスとダッキング、ボイスの優先度管理、先読みリミッター、オーディオデバイスが失われたときの復旧を実装しています。音楽はレイヤー構成で、戦闘の激しさと自機の色に合わせて変わります。
- **プログラムで生成した音。** 音楽と 64 個の効果音は Python スクリプトで生成しています。全曲が 3 音のモチーフを共有し、効果音はどの曲とも合う 5 音（D E G A C）だけを使っています。
- **重さで決まるヒット演出（Impact、TimeFlow）。** 撃墜時のヒットストップ、画面の揺れ、フラッシュ、音は、敵の大きさに応じて決まります。スローモーションはロジックのステップ間を補間するため、どの速度でも滑らかに動きます。
- **ビーム表現（BeamFx）。** ゲーム内のビームはすべて 1 つのモジュールで描いています。当たり判定は直線で固定し、アニメーションはその内側に収めて弾より暗くしています。
- **ウィンドウなしで動くゲームロジック。** ボットが実際のゲームコードで何千回もプレイし、バランス変更の影響を測ります。結果は[バランスレポート](docs/balance-report.md)（英語）にまとめています。ボス、ウェーブ、モジュール、セーブは自動テストで確認しています。

詳しい構成は [ARCHITECTURE.md](ARCHITECTURE.md) にあります。

## ビルドと実行

必要なもの：Windows 10 / 11（x64）、「C++ によるデスクトップ開発」を入れた Visual Studio 2026（ツールセット v145）、Windows SDK 10.0.26100.0。

1. `GE_06.slnx` を開きます。
2. **x64 / Release** を選び、`F5` を押します。

ビルド済みの実行ファイルもあります。[GitHub Actions](https://github.com/DeerXC/POLARITY-SHIFT/actions/workflows/ci.yml) の成功した実行には **POLARITY-SHIFT-win64** アーティファクトが付いています（ダウンロードには GitHub へのサインインが必要）。プログラムは `x64/Release/GE_06.exe` です。

ビルドでシェーダーのコンパイルと `assets/` のコピーが行われます。ビルドと実行に Python は要りません。生成済みの音は `assets/` に入っています。セーブ（`save.dat`、`history.dat`、`meta.sav`）と `config.ini` は exe の隣に書き込まれます。

## テストとツール

```
make -C tools test        # すべてのテストをビルドして実行
make -C tools sim         # バランスシミュレーター（ボットが 200 回プレイ）
```

テストは Linux の g++ でビルドしています（GitHub Actions も同じ方法で実行します）。Windows では WSL か MSYS2 で実行できます。

音と星空は Python スクリプトで生成します（Python 3.12、`numpy`、`scipy`、`soundfile`。星空には `Pillow`。`ffmpeg` は任意）。音づくりのルールは [tools/audio/README.md](tools/audio/README.md) に書いています。

```
python tools/audio/build_sfx.py --check     # すべての効果音を生成して測定
python tools/audio/build_bgm.py --check     # すべての楽譜を解析
python tools/audio/build_sfx.py             # assets/audio/se に書き出し
python tools/audio/build_bgm.py             # assets/audio/bgm に書き出し（約 8 分）
python tools/make_galaxy.py --png assets/textures/effects/galaxy.png --stars src/game/GalaxyStars.h   # 背景の天の川
```

## ディレクトリ構成

```
src/core    ウィンドウ、Direct3D 11、描画、XAudio2、入力、設定
src/game    自機、敵、ウェーブ、戦闘、エフェクト、シーン
src/boss    3 フェーズのボス
src/rogue   モジュール、成長要素、バランス数値
src/ui      HUD、メニュー、画面遷移
shaders/    HLSL
assets/     テクスチャ、フォント、音楽、効果音、翻訳（中 / 日 / 英）
tools/      テスト、バランスシミュレーター、音・星空・アートの生成ツール
```

## 設計と検証

ゲームデザイン、アートの方向性、バランス調整は作者が行いました。`tools/` のテストとシミュレーターで、ゲームが設計どおりに動くことを確認しています。

## クレジットとライセンス

- **ソースコード**（`src/`、`shaders/`、`tools/`）：MIT。[LICENSE](LICENSE) を参照。
- **アート、音楽、効果音**（フォントを除く `assets/`）：© DeerXC、全著作権を留保します。音楽と効果音は `tools/audio` のスクリプトで生成していて、スクリプトは MIT ですが、生成したファイルは MIT ではありません。
- **フォント**（`assets/fonts`）：Chakra Petch、Dela Gothic One、M PLUS 1、Noto Sans SC、Smiley Sans（得意黒）。それぞれ SIL Open Font License で、ライセンス文は各フォントの隣に置いています。
- **`stb_vorbis`**（`src/third_party`）：パブリックドメイン。作者は Sean Barrett です。
- ビジュアルは『ペルソナ3 リロード』と『ペルソナ5 ザ・ロイヤル』のキービジュアルに着想を得ています。これらの作品のアセット、フォント、ロゴ、音楽は使用しておらず、このプロジェクトは ATLUS、SEGA とは関係ありません。
