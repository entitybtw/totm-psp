<div align="center">

# Tomb of the Mask PSP

**ファンによる Tomb of the Mask と Tomb of the Mask: Color の Sony PSP 移植版**

[English](./README.md) · [Русский](./README_RU.md) · [Deutsch](./README_DE.md) · [Español](./README_ES.md) · [Français](./README_FR.md) · [Italiano](./README_IT.md) · [Português](./README_PT.md) · **日本語** · [한국어](./README_KO.md) · [繁體中文](./README_ZH.md)

<br>

[![License: GPL-3.0](https://img.shields.io/badge/license-GPL--3.0-brightgreen)](./LICENSE)

</div>

<br>

ゲーム全体が C でゼロから書かれ、PSP 上でネイティブに動きます。ストーリーのステージ、エンドレスのアーケード、マスクとショップ、宝箱のルーレット、ミッション、復活、設定まで、オリジナル版のステージ・グラフィック・音楽・効果音で遊べます。

これは非営利のファンプロジェクトです。Playgendary とは関係がなく、承認も受けていません。**このリポジトリにもリリースにもゲームのファイルは含まれていません。** ビルダーが、あなた自身のコンピューター上で、あなたが持っている Android 版のゲームからゲームを作ります。

**完全にバイブコーディングで作られています。** このリポジトリのコード（エンジン、ビルダー、ツール）はすべて、メンテナーの指示とテストのもとで AI コーディングアシスタント（Claude）が書いたものです。

## 目次

- [特徴](#特徴)
- [必要なもの](#必要なもの)
- [ビルダー](#ビルダー)
  - [ダウンロード](#ダウンロード)
  - [ウィンドウでビルドする](#ウィンドウでビルドする)
  - [コマンドラインでビルドする](#コマンドラインでビルドする)
  - [すべてのオプション](#すべてのオプション)
  - [ビルダーが行う処理](#ビルダーが行う処理)
  - [問題が起きたとき](#問題が起きたとき)
- [PSP へのインストール](#psp-へのインストール)
- [操作方法](#操作方法)
- [セーブと設定](#セーブと設定)
- [開発状況](#開発状況)
- [ソースからビルドする](#ソースからビルドする)
- [クレジットと参考資料](#クレジットと参考資料)
- [ライセンス](#ライセンス)

## 特徴

- **ストーリー:** お持ちの Android 版にあるすべてのステージ(1.15.1 では 550、1.2.28 では 300)。星、ドット、その報酬、復活つき。
- **エンドレスのアーケード:** トラップ、モンスター、パワーアップ、ゾーン、スタートゲートつき。
- **マスク、ショップ、パワーアップの強化**、宝箱のルーレット、ミッション、レベル。価格やタイミングはお持ちのゲームから読み取ります。
- **10 言語:** 英語、ロシア語、ドイツ語、スペイン語、フランス語、イタリア語、ポルトガル語、日本語、韓国語、繁体字中国語。
- メモリースティックへの**セーブ**、標準で **60 fps**(設定で 30 fps に変更可能)。
- PSP-1000(32 MB)を含むすべての PSP モデルと PPSSPP で動作します。

## 動作確認済みのゲームバージョン

この移植は次の Android 版で作成・テストされています。**必ずこれらを使ってください**。それ以外はビルダーが受け付けません。

| ゲーム | バージョン | パッケージ |
|---|---|---|
| Tomb of the Mask | **1.15.1** (推奨) | `com.playgendary.tom` |
| Tomb of the Mask | **1.2.28** | `com.happymagenta.fromcore` |
| Tomb of the Mask: Color | **1.10.57** | `com.playgendary.tombpaint` |

## 必要なもの

1. **Android 版 Tomb of the Mask**: ご自身の `.apk`、`.xapk` または `.apkm` ファイル。
   ビルダーが受け付けるのは次の 2 つのバージョンだけです。

   | バージョン | パッケージ | 備考 |
   |---|---|---|
   | **1.15.1**(推奨) | `com.playgendary.tom` | 550 ステージ、40 マスク、壁スイッチあり |
   | **1.2.28** | `com.happymagenta.fromcore` | 300 ステージ、16 マスク、壁スイッチなし。パッケージにない機能は非表示になります |

   ほかのバージョンもビルダーに表示されますが、使用はされません(1.26.1 以降はデータの一部をサーバー上に置いているため)。
2. お使いのコンピューター用の**ビルダー**。[リリース](https://github.com/entitybtw/totm-psp/releases/latest)から入手できます。
3. カスタムファームウェアを導入した PSP、または PPSSPP エミュレーター。

ほかには何も要りません。キーも、追加のプロジェクトファイルも、ビルド中のインターネット接続も不要です。

## ビルダー

ビルダーは変換ツールです。パッケージからステージ、グラフィック、サウンド、フォント、テキスト、バランスデータを読み取り、PSP エンジンと一緒に 1 つの `EBOOT.PBP` にまとめます。同じプログラムにウィンドウとコマンドラインの両方があります。

### ダウンロード

| ファイル | システム |
|---|---|
| `totm-builder.exe` | Windows 10/11, 64-bit |
| `totm-builder-bin` | Linux x86-64 |
| `totm_builder-<version>-py3-none-any.whl` | Python 3.10+ があるすべてのシステム (`pip install`) |

各ビルドは単一ファイルで、追加のインストールは不要です。Linux では先に実行可能にしてください (`chmod +x`)。引数なしでウィンドウが開き、`build` / `scan` でターミナルで動きます:

```sh
./totm-builder-bin            # GUI
./totm-builder-bin build      # CLI
./totm-builder-bin --help
```

### ウィンドウでビルドする

1. ビルダーを起動します(引数なしで起動するとウィンドウが開きます)。
2. **Find files**(ファイルを探す)を押してパッケージのあるフォルダーを選ぶか、パッケージファイルを直接選びます。見つかったゲームとバージョンがウィンドウに表示されます。
3. 任意: 出力フォルダー、PSP メニューでのタイトル、フォルダー名、アイコン(`ICON0`、144×80 に合わせます)、背景(`PIC1`、480×272 に合わせます)を変更できます。
4. **BUILD**(ビルド)を押します。各ステップと進行状況がウィンドウに表示されます。ビルドは通常 1 分以内に終わります。
5. **Open folder**(フォルダーを開く)を押すと結果を確認できます。`EBOOT.PBP` の入った `TombOfTheMask` フォルダーができています。

**アイコンと背景:** **Make them from the game logo** にチェック (既定) があると、ビルダーはパッケージのロゴを黒背景に置いて `ICON0` と `PIC1` を作り、プレビューを表示します。自分の画像を指定するとそちらが使われます。

### コマンドラインでビルドする

パッケージをフォルダーに置き、そのフォルダーで次を実行します。

```sh
totm-builder build
```

または、ファイルと出力フォルダーを指定します。

```sh
totm-builder build --apk ~/Downloads/com.playgendary.tom_1.15.1.apk -o ~/psp
```

ほかの例:

```sh
totm-builder scan ~/Downloads                 # フォルダー内のゲームファイルを一覧表示
totm-builder build --dir ~/Downloads          # そのフォルダーでパッケージを探す
totm-builder build --title "TotM" --icon my_icon.png
totm-builder build --no-input -q              # スクリプト用: 何も質問せず、結果だけを出力
totm-builder gui                              # ウィンドウを開く
```

使えるパッケージがフォルダーに複数ある場合、ビルダーはどれを使うかを尋ねます(`--no-input` を付けると、代わりにエラーで終了します)。

### すべてのオプション

`totm-builder build`:

| オプション | 意味 | 既定値 |
|---|---|---|
| `--apk FILE` | パッケージ(`.apk` / `.xapk` / `.apkm`) | `--dir` 内を検索 |
| `--dir DIR` | パッケージを探す場所 | 現在のフォルダー |
| `-o`, `--out DIR` | 出力フォルダー | 現在のフォルダー |
| `--game totm\|color` | ビルドするゲーム | パッケージのゲーム |
| `--title TEXT` | PSP メニューでのタイトル | `Tomb Of The Mask` |
| `--folder NAME` | `PSP/GAME` 内のフォルダー名 | `TombOfTheMask` |
| `--icon IMAGE` | `ICON0` 画像、144×80 に合わせる | ゲームのロゴ |
| `--background IMAGE` | `PIC1` 画像、480×272 に合わせる | なし |
| `--engine EBOOT` | 別のエンジンの `EBOOT.PBP` を使う | 同梱のエンジン |
| `--data-file` | データを別ファイル `TOTM.DAT` としても書き出す(エミュレーターでのテスト用) | オフ |
| `-v`, `--verbose` | 抽出の各ステップを表示 | オフ |
| `-q`, `--quiet` | エラーと結果のパスだけを表示 | オフ |
| `--no-input` | 何も質問しない。パッケージが見つからなければエラー | オフ |

そのほかのコマンド: `totm-builder scan [DIR]`、`totm-builder gui`、`totm-builder --version`、`totm-builder build --help`。

### ビルダーが行う処理

1. **パッケージの確認**: ゲーム、バージョン、ファイルがそろっているか。
2. **ステージ**: ストーリーのステージとアーケードのセクション。
3. **サウンドと音楽**: ゲームのサウンドバンクをデコードし、PSP 向けにリサンプリングします。
4. **グラフィック、フォント、テキスト**: スプライト、タイルアトラス、10 言語すべてのグリフフォントを、パレット付きの PSP テクスチャに変換します。
5. **バランス**: 価格、パワーアップ、経験値、ミッション、マスクを、ゲームのコードとデータから読み取ります。お持ちのバージョンにない機能はオフになります。
6. **パッケージング**: アイコンとタイトルと一緒に、1 つのデータファイルを `EBOOT.PBP` の中に収めます。

すべての作業は一時フォルダーで行われ、終了後に削除されます。残るのは完成した `EBOOT.PBP` だけです。できたものはご自身の PSP 用です。ゲームのファイルが含まれているので、共有しないでください。

### 問題が起きたとき

- **"No game file found"(ゲームファイルが見つからない)**: `--dir` か `--apk` でファイルを指定するか、ウィンドウの **Find files** を使ってください。分割パッケージは、中に入っている `.apk` の一部ではなく、`.xapk` / `.apkm` 全体を指定する必要があります。
- **バージョンが表示されるが使われない**: 対応しているのは 1.15.1 と 1.2.28 だけです(上記参照)。
- **ビルドが失敗する**: `-v` を付けてもう一度実行し、その出力を添えて issue を作成してください。

## PSP へのインストール

`TombOfTheMask` フォルダー(中に `EBOOT.PBP` が入ったもの)をメモリースティックの `PSP/GAME/` にコピーし、ゲームメニューから起動します。PPSSPP では、その `EBOOT.PBP` を開きます。

## 操作方法

| ボタン | 動作 |
|---|---|
| 十字キー | 移動。メニューではボタン間を移動 |
| X | 決定。ステージ中に X を 2 回押すとシールド |
| O | 戻る。ステージ中は一時停止 |
| START | 一時停止 |
| L / R | メニューのタブ |
| TRIANGLE | 宝箱 |
| アナログスティック | カーソル |

## セーブと設定

進行状況、コイン、マスク、設定は、通常の PSP セーブデータとしてメモリースティックに保存されます。**Settings**(設定)には次の項目があります: 進行状況のロード、セーブ、リセット、音楽、効果音、60 fps(オフ = 30 fps)、クレジット、言語(最初は英語。ボタンを押すたびに 10 言語が順に切り替わります)。

## 開発状況

**完成しています。** オリジナル版のすべての画面、モード、仕組みが移植されています。550 のストーリーステージはすべて自動ルートテストでクリアされており、PPSSPP と実機の PSP-1000 で最初から最後までプレイ済みです。PSP の画面に合わせるため、いくつかの細部は意図的に変えています(たとえばタイトル画面の水)。バグ報告やアイデアは [issue トラッカー](https://github.com/entitybtw/totm-psp/issues)へどうぞ。

**Tomb of the Mask: Color** は同じリポジトリ内の別エンジンとして移植済みです。レベル、塗り、パレット、マスク、復活、メニューと設定は、あなたの Color 1.10.57 から動作します。詳細: [docs/COLOR.md](docs/COLOR.md)。

## ソースからビルドする

[pspdev](https://github.com/pspdev/pspdev) ツールチェーン、C コンパイラー、Python 3.10 以上、そして PSP テストには PPSSPP が必要です。

```sh
python3 -m venv .venv && .venv/bin/pip install -e builder
make engine                  # エンジンのみ: build/engine/EBOOT.PBP(ゲームデータなし)
make game APK=<package>      # ビルダーを通した完全なゲーム
make test                    # ホストテスト(ルール、ステージ、経済、ビルダー)
make test-psp                # ヘッドレス PPSSPP での起動テスト
```

`APK` はまず `~/totm-assets` で探されます(`ASSETS_DIR` で変更できます)。
単体で動くビルダーのパッケージを作るには: `builder/packaging/build.sh`。

開発者向けドキュメント: [docs/README.md](docs/README.md)(構成とアーキテクチャ)、[docs/BUILDER.md](docs/BUILDER.md)(ビルダーの詳細)、[docs/TESTING.md](docs/TESTING.md)(各テストとそれが確認する内容)。

## クレジットと参考資料

### ゲームと参考資料

- **[Tomb of the Mask](https://play.google.com/store/apps/details?id=com.playgendary.tom)**(Playgendary): オリジナルのゲーム。ステージ、グラフィック、フォント、音楽、効果音、テキストは、お持ちの Android 版から読み取ります。
- **[Tomb of the Mask](https://scratch.mit.edu/projects/996379166)**、**JloAu** によるプロジェクト([TurboWarp](https://turbowarp.org/996379166)): この移植版が最初に参考にした動作、メニュー、ストーリーの流れ。
- **[NumPlay](https://github.com/Mason363/NumPlay)**(**Mason363**、GPL-3.0): `src/arcade/` にあるステージとアーケードのルール。
- **[Funox の Tomb of the Mask](https://funox.com/en/game/tomb-of-the-mask)**(Unity WebGL 版): レイアウト、ポップアップ、ショップ、宝箱のルーレット、画面遷移の参考。
- **[pg.io の Tomb of the Mask: Color](https://pg.io/game/totm2)**: Color 移植版の参考。

### エンジン(PSP)

- **[pspdev / PSPSDK](https://github.com/pspdev/pspdev)**: ツールチェーン、SDK ライブラリ(`sceGu`、オーディオ、操作、電源、RTC)、EBOOT のパッケージング。
- **[stb_vorbis](https://github.com/nothings/stb)**(Sean Barrett、パブリックドメイン / MIT): 音楽デコーダー。`tools/vendor/stb_vorbis.c` として同梱。

### ビルダー

- **[UnityPy](https://github.com/K0lb3/UnityPy)**(K0lb3): Android パッケージの Unity アセットを読み取ります。
- **[fmod_toolkit](https://github.com/K0lb3/fmod_toolkit)**(K0lb3、FMOD ライブラリと併用): ゲームの FSB5 サウンドバンクをデコードします。
- **[Pillow](https://python-pillow.org)**、**[NumPy](https://numpy.org)**: 画像とサンプルの処理。
- **[python-soundfile](https://github.com/bastibe/python-soundfile)**(libsndfile)と **[python-soxr](https://github.com/dofuuz/python-soxr)**(libsoxr): オーディオの Vorbis エンコードとリサンプリング。
- **[Rich](https://github.com/Textualize/rich)**: コマンドラインの出力。
- **[PySide6 / Qt for Python](https://doc.qt.io/qtforpython-6/)**: ビルダーのウィンドウ。
- **[PyInstaller](https://pyinstaller.org)**: 単体で動くビルダーのパッケージ。

### 調査とテスト

- **[PPSSPP](https://www.ppsspp.org)**: 開発とヘッドレス起動テスト(`make test-psp`)に使うエミュレーター。

## ライセンス

[GNU GPL v3.0](./LICENSE): アーケードのルールが GPL-3.0 のコードに由来するため、移植版全体が GPL-3.0 です。ゲーム自体のファイルはこのライセンスの対象外であり、ここでは配布していません。

Tomb of the Mask および Tomb of the Mask: Color は各権利者の商標であり、ここでは本移植版が対応するゲームを示すためにのみ使用しています。権利者の方でご懸念がある場合は [issue を作成](https://github.com/entitybtw/totm-psp/issues) してください。
