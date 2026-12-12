<div align="center">

# Tomb of the Mask PSP

**由玩家製作的 Tomb of the Mask 與 Tomb of the Mask: Color Sony PSP 移植版**

[English](./README.md) · [Русский](./README_RU.md) · [Deutsch](./README_DE.md) · [Español](./README_ES.md) · [Français](./README_FR.md) · [Italiano](./README_IT.md) · [Português](./README_PT.md) · [日本語](./README_JA.md) · [한국어](./README_KO.md) · **繁體中文**

<br>

[![License: GPL-3.0](https://img.shields.io/badge/license-GPL--3.0-brightgreen)](./LICENSE)

</div>

<br>

整個遊戲以 C 語言從零寫成,在 PSP 上原生執行:故事關卡、無盡街機模式、面具與商店、寶箱轉盤、任務、復活與設定,都使用原版遊戲的關卡、美術、音樂與音效。

這是非商業的玩家自製專案,與 Playgendary 沒有任何關係,也未經其認可。**本儲存庫和發行版中都不包含任何遊戲檔案。** 建置工具會在你自己的電腦上,用你自己持有的 Android 版遊戲製作出這個遊戲。

**完全以 Vibe Coding 方式開發。** 本儲存庫中的所有程式碼（引擎、建置工具與工具程式）皆由 AI 程式設計助理（Claude）在維護者的指導與測試下撰寫。

## 目錄

- [功能](#功能)
- [需要準備的東西](#需要準備的東西)
- [建置工具](#建置工具)
  - [下載](#下載)
  - [在視窗中建置](#在視窗中建置)
  - [在命令列中建置](#在命令列中建置)
  - [所有選項](#所有選項)
  - [建置工具做了什麼](#建置工具做了什麼)
  - [常見問題](#常見問題)
- [安裝到 PSP](#安裝到-psp)
- [操作方式](#操作方式)
- [存檔與設定](#存檔與設定)
- [開發狀態](#開發狀態)
- [從原始碼建置](#從原始碼建置)
- [致謝與來源](#致謝與來源)
- [授權](#授權)

## 功能

- **故事模式:** 你的 Android 版本中的所有關卡(1.15.1 有 550 關,1.2.28 有 300 關),包含星星、點數、相應獎勵與復活。
- **無盡街機模式:** 包含陷阱、怪物、道具、區域與起點閘門。
- **面具、商店與道具升級**、寶箱轉盤、任務與等級,價格與時間設定都從你的遊戲中讀取。
- **十種語言:** 英文、俄文、德文、西班牙文、法文、義大利文、葡萄牙文、日文、韓文與繁體中文。
- **存檔**於記憶卡,預設 **60 fps**(可在設定中改為 30 fps)。
- 可在所有 PSP 機型上執行,包括 PSP-1000(32 MB),也可在 PPSSPP 上執行。

## 已測試的遊戲版本

本移植正是以下列 Android 版本製作與測試的。**請務必使用這些版本**:其他版本會被建置工具拒絕。

| 遊戲 | 版本 | 套件 |
|---|---|---|
| Tomb of the Mask | **1.15.1** (推薦) | `com.playgendary.tom` |
| Tomb of the Mask | **1.2.28** | `com.happymagenta.fromcore` |
| Tomb of the Mask: Color | **1.10.57** | `com.playgendary.tombpaint` |

## 需要準備的東西

1. **Android 版 Tomb of the Mask**:你自己的 `.apk`、`.xapk` 或 `.apkm` 檔案。
   建置工具只接受以下兩個版本:

   | 版本 | 套件 | 說明 |
   |---|---|---|
   | **1.15.1**(建議) | `com.playgendary.tom` | 550 個關卡、40 個面具、有牆壁開關 |
   | **1.2.28** | `com.happymagenta.fromcore` | 300 個關卡、16 個面具、沒有牆壁開關;套件中沒有的功能會被隱藏 |

   其他版本會顯示在建置工具中,但不會被使用(1.26.1 及之後的版本有部分資料放在伺服器上)。
2. 適用於你電腦的**建置工具**,可從[發行版](https://github.com/entitybtw/totm-psp/releases/latest)取得。
3. 安裝了自製韌體的 PSP,或 PPSSPP 模擬器。

除此之外什麼都不需要:不需要金鑰、不需要額外的專案檔案,建置時也不需要網路連線。

## 建置工具

建置工具是一個轉換器。它從你的套件中讀取關卡、美術、音效、字型、文字與平衡資料,再與 PSP 引擎一起打包成一個 `EBOOT.PBP`。同一個程式同時提供視窗介面與命令列。

### 下載

| 檔案 | 系統 |
|---|---|
| `totm-builder.exe` | Windows 10/11, 64-bit |
| `totm-builder-bin` | Linux x86-64 |
| `totm_builder-<version>-py3-none-any.whl` | 任何裝有 Python 3.10+ 的系統 (`pip install`) |

每個建置都是單一檔案,無需另外安裝;在 Linux 上請先設為可執行 (`chmod +x`)。不帶參數會開啟視窗,使用 `build` / `scan` 則在終端機中運行:

```sh
./totm-builder-bin            # GUI
./totm-builder-bin build      # CLI
./totm-builder-bin --help
```

### 在視窗中建置

1. 啟動建置工具(不帶參數啟動時會開啟視窗)。
2. 按下 **Find files**(尋找檔案)並選擇放有套件的資料夾,或直接選擇套件檔案。視窗會顯示找到的遊戲與版本。
3. 可選:更改輸出資料夾、PSP 選單中的標題、資料夾名稱、圖示(`ICON0`,縮放至 144×80)或背景(`PIC1`,縮放至 480×272)。
4. 按下 **BUILD**(建置)。視窗中會顯示各個步驟與進度;建置通常不到一分鐘就會完成。
5. 按下 **Open folder**(開啟資料夾)查看結果:一個內含 `EBOOT.PBP` 的 `TombOfTheMask` 資料夾。

**圖示與背景:** 勾選 **Make them from the game logo**(預設)時,建置工具會從你的套件取出標誌、放在黑底上,產生 `ICON0` 與 `PIC1` 並顯示預覽。你自己的圖片會取代它們。

### 在命令列中建置

把套件放進一個資料夾,然後在該資料夾中執行:

```sh
totm-builder build
```

或指定檔案與輸出資料夾:

```sh
totm-builder build --apk ~/Downloads/com.playgendary.tom_1.15.1.apk -o ~/psp
```

更多範例:

```sh
totm-builder scan ~/Downloads                 # 列出資料夾中的遊戲檔案
totm-builder build --dir ~/Downloads          # 在該資料夾中尋找套件
totm-builder build --title "TotM" --icon my_icon.png
totm-builder build --no-input -q              # 供腳本使用:不詢問任何問題,只輸出結果
totm-builder gui                              # 開啟視窗
```

當一個資料夾中有多個可用的套件時,建置工具會詢問要使用哪一個(加上 `--no-input` 則會直接以錯誤結束)。

### 所有選項

`totm-builder build`:

| 選項 | 意義 | 預設值 |
|---|---|---|
| `--apk FILE` | 套件(`.apk` / `.xapk` / `.apkm`) | 在 `--dir` 中搜尋 |
| `--dir DIR` | 尋找套件的位置 | 目前資料夾 |
| `-o`, `--out DIR` | 輸出資料夾 | 目前資料夾 |
| `--game totm\|color` | 要建置的遊戲 | 套件所屬的遊戲 |
| `--title TEXT` | PSP 選單中的標題 | `Tomb Of The Mask` |
| `--folder NAME` | `PSP/GAME` 中的資料夾名稱 | `TombOfTheMask` |
| `--icon IMAGE` | `ICON0` 圖片,縮放至 144×80 | 遊戲標誌 |
| `--background IMAGE` | `PIC1` 圖片,縮放至 480×272 | 無 |
| `--engine EBOOT` | 使用另一個引擎的 `EBOOT.PBP` | 內附的引擎 |
| `--data-file` | 另外把資料寫成獨立的 `TOTM.DAT`(供模擬器測試) | 關閉 |
| `-v`, `--verbose` | 顯示每個擷取步驟 | 關閉 |
| `-q`, `--quiet` | 只顯示錯誤與結果路徑 | 關閉 |
| `--no-input` | 不詢問任何問題;找不到套件時以錯誤結束 | 關閉 |

其他指令:`totm-builder scan [DIR]`、`totm-builder gui`、`totm-builder --version`、`totm-builder build --help`。

### 建置工具做了什麼

1. **檢查套件**:遊戲、版本,以及檔案是否完整。
2. **關卡**:故事關卡與街機模式的區段。
3. **音效與音樂**:解碼遊戲的音效庫,並為 PSP 重新取樣。
4. **美術、字型與文字**:將精靈圖、圖塊圖集與十種語言的字形字型轉換為帶調色盤的 PSP 材質。
5. **平衡**:從遊戲的程式碼與資料中讀取價格、道具、經驗值、任務與面具。你的版本中沒有的功能會被關閉。
6. **打包**:將一個資料檔連同圖示與標題放進 `EBOOT.PBP` 中。

所有工作都在暫存資料夾中進行,完成後會刪除;只會留下完成的 `EBOOT.PBP`。結果只供你自己的 PSP 使用:請勿分享,因為其中包含遊戲的檔案。

### 常見問題

- **"No game file found"(找不到遊戲檔案)**:用 `--dir` 或 `--apk` 指向該檔案,或在視窗中使用 **Find files**。分割套件必須是完整的 `.xapk` / `.apkm`,而不是其中的某一個 `.apk` 部分。
- **版本有列出但沒有被使用**:只支援 1.15.1 與 1.2.28(見上文)。
- **建置失敗**:加上 `-v` 再執行一次,並附上輸出內容開一個 issue。

## 安裝到 PSP

把 `TombOfTheMask` 資料夾(內含 `EBOOT.PBP`)複製到記憶卡的 `PSP/GAME/`,然後從遊戲選單啟動。在 PPSSPP 中,開啟該 `EBOOT.PBP` 即可。

## 操作方式

| 按鈕 | 動作 |
|---|---|
| 方向鍵 | 移動;在選單中於按鈕之間移動 |
| X | 確認;在關卡中連按兩次 X 使用護盾 |
| O | 返回;在關卡中為暫停 |
| START | 暫停 |
| L / R | 選單分頁 |
| TRIANGLE | 寶箱 |
| 類比搖桿 | 游標 |

## 存檔與設定

進度、金幣、面具與設定會以一般的 PSP 存檔形式儲存在記憶卡上。**Settings**(設定)中有:讀取、儲存與重設進度;音樂;音效;60 fps(關閉 = 30 fps);製作名單;語言(一開始為英文;每按一次按鈕會在十種語言之間依序切換)。

## 開發狀態

**已完成。** 原版遊戲的每個畫面、模式與機制都已移植;全部 550 個故事關卡都已通過自動路線測試,並且已在 PPSSPP 與實機 PSP-1000 上從頭玩到尾。因應 PSP 螢幕,有少數細節是刻意做得不同的(例如標題畫面中的水)。歡迎在 [issue 追蹤系統](https://github.com/entitybtw/totm-psp/issues)回報錯誤或提出想法。

**Tomb of the Mask: Color** 已作為同一個儲存庫中的獨立引擎移植完成:關卡、塗色、調色盤、面具、復活、選單與設定都由你自己的 Color 1.10.57 運行。詳情: [docs/COLOR.md](docs/COLOR.md)。

## 從原始碼建置

你需要 [pspdev](https://github.com/pspdev/pspdev) 工具鏈、C 編譯器、Python 3.10 以上,以及用於 PSP 測試的 PPSSPP。

```sh
python3 -m venv .venv && .venv/bin/pip install -e builder
make engine                  # 只建置引擎:build/engine/EBOOT.PBP(不含遊戲資料)
make game APK=<package>      # 透過建置工具產生完整的遊戲
make test                    # 主機端測試(規則、關卡、經濟、建置工具)
make test-psp                # 在無介面 PPSSPP 中進行開機測試
```

`APK` 會先在 `~/totm-assets` 中尋找(可用 `ASSETS_DIR` 更改)。
要製作可獨立執行的建置工具套件:`builder/packaging/build.sh`。

開發者文件:[docs/README.md](docs/README.md)(目錄結構與架構)、[docs/BUILDER.md](docs/BUILDER.md)(建置工具詳細說明)、[docs/TESTING.md](docs/TESTING.md)(每項測試及其證明的內容)。

## 致謝與來源

### 遊戲與參考

- **[Tomb of the Mask](https://play.google.com/store/apps/details?id=com.playgendary.tom)**(Playgendary):原版遊戲。其關卡、美術、字型、音樂、音效與文字都是從你持有的 Android 版中讀取。
- **[Tomb of the Mask](https://scratch.mit.edu/projects/996379166)**,**JloAu** 的專案([TurboWarp](https://turbowarp.org/996379166)):本移植版最初參照的行為、選單與故事流程。
- **[NumPlay](https://github.com/Mason363/NumPlay)**(**Mason363**,GPL-3.0):`src/arcade/` 中的關卡與街機模式規則。
- **[Funox 上的 Tomb of the Mask](https://funox.com/en/game/tomb-of-the-mask)**(Unity WebGL 版):版面配置、彈出視窗、商店、寶箱轉盤與畫面轉場的參考。
- **[pg.io 上的 Tomb of the Mask: Color](https://pg.io/game/totm2)**:Color 移植版的參考。

### 引擎(PSP)

- **[pspdev / PSPSDK](https://github.com/pspdev/pspdev)**:工具鏈、SDK 函式庫(`sceGu`、音訊、操作、電源、RTC)與 EBOOT 打包。
- **[stb_vorbis](https://github.com/nothings/stb)**(Sean Barrett,公有領域 / MIT):音樂解碼器,以 `tools/vendor/stb_vorbis.c` 的形式內附。

### 建置工具

- **[UnityPy](https://github.com/K0lb3/UnityPy)**(K0lb3):讀取 Android 套件中的 Unity 資源。
- **[fmod_toolkit](https://github.com/K0lb3/fmod_toolkit)**(K0lb3,搭配 FMOD 函式庫):解碼遊戲的 FSB5 音效庫。
- **[Pillow](https://python-pillow.org)**、**[NumPy](https://numpy.org)**:影像與取樣處理。
- **[python-soundfile](https://github.com/bastibe/python-soundfile)**(libsndfile)與 **[python-soxr](https://github.com/dofuuz/python-soxr)**(libsoxr):音訊的 Vorbis 編碼與重新取樣。
- **[Rich](https://github.com/Textualize/rich)**:命令列輸出。
- **[PySide6 / Qt for Python](https://doc.qt.io/qtforpython-6/)**:建置工具的視窗。
- **[PyInstaller](https://pyinstaller.org)**:可獨立執行的建置工具套件。

### 研究與測試

- **[PPSSPP](https://www.ppsspp.org)**:用於開發與無介面開機測試(`make test-psp`)的模擬器。

## 授權

[GNU GPL v3.0](./LICENSE):街機模式的規則來自 GPL-3.0 程式碼,因此整個移植版採用 GPL-3.0。遊戲本身的檔案不在此授權範圍內,也不在此處散布。

Tomb of the Mask 與 Tomb of the Mask: Color 為其各自所有者的商標,此處僅用於指稱本移植版所支援的遊戲。權利人如有疑慮,請[開立 issue](https://github.com/entitybtw/totm-psp/issues)。
