<div align="center">

# Tomb of the Mask PSP

**팬이 만든 Tomb of the Mask 및 Tomb of the Mask: Color의 Sony PSP 이식판**

[English](./README.md) · [Русский](./README_RU.md) · [Deutsch](./README_DE.md) · [Español](./README_ES.md) · [Français](./README_FR.md) · [Italiano](./README_IT.md) · [Português](./README_PT.md) · [日本語](./README_JA.md) · **한국어** · [繁體中文](./README_ZH.md)

<br>

[![License: GPL-3.0](https://img.shields.io/badge/license-GPL--3.0-brightgreen)](./LICENSE)

</div>

<br>

게임 전체가 C로 처음부터 새로 작성되어 PSP에서 네이티브로 실행됩니다. 스토리 스테이지, 끝없는 아케이드, 마스크와 상점, 상자 룰렛, 미션, 부활, 설정까지 원작 게임의 스테이지, 그래픽, 음악, 효과음 그대로 즐길 수 있습니다.

이 프로젝트는 비상업적인 팬 프로젝트입니다. Playgendary와 관련이 없으며 승인을 받지도 않았습니다. **이 저장소와 릴리스에는 게임 파일이 들어 있지 않습니다.** 빌더가 여러분의 컴퓨터에서, 여러분이 가진 Android 게임으로 게임을 만듭니다.

**완전히 바이브 코딩으로 만들어졌습니다.** 이 저장소의 모든 코드(엔진, 빌더, 도구)는 메인테이너의 지시와 테스트 아래 AI 코딩 어시스턴트(Claude)가 작성했습니다.

## 목차

- [기능](#기능)
- [필요한 것](#필요한-것)
- [빌더](#빌더)
  - [다운로드](#다운로드)
  - [창에서 빌드하기](#창에서-빌드하기)
  - [명령줄에서 빌드하기](#명령줄에서-빌드하기)
  - [모든 옵션](#모든-옵션)
  - [빌더가 하는 일](#빌더가-하는-일)
  - [문제 해결](#문제-해결)
- [PSP에 설치하기](#psp에-설치하기)
- [조작법](#조작법)
- [세이브와 설정](#세이브와-설정)
- [진행 상황](#진행-상황)
- [소스에서 빌드하기](#소스에서-빌드하기)
- [크레딧과 출처](#크레딧과-출처)
- [라이선스](#라이선스)

## 기능

- **스토리:** 가지고 있는 Android 버전의 모든 스테이지(1.15.1은 550개, 1.2.28은 300개). 별, 점, 그 보상과 부활 포함.
- **끝없는 아케이드:** 함정, 몬스터, 파워업, 구역, 시작 게이트 포함.
- **마스크, 상점, 파워업 강화**, 상자 룰렛, 미션과 레벨. 가격과 타이밍은 가지고 있는 게임에서 읽어 옵니다.
- **10개 언어:** 영어, 러시아어, 독일어, 스페인어, 프랑스어, 이탈리아어, 포르투갈어, 일본어, 한국어, 번체 중국어.
- 메모리 스틱에 **세이브**, 기본 **60 fps**(설정에서 30 fps로 변경 가능).
- PSP-1000(32 MB)을 포함한 모든 PSP 모델과 PPSSPP에서 실행됩니다.

## 테스트된 게임 버전

이 이식은 정확히 다음 Android 버전으로 만들고 테스트했습니다. **반드시 이 버전을 사용하세요**. 다른 버전은 빌더가 거부합니다.

| 게임 | 버전 | 패키지 |
|---|---|---|
| Tomb of the Mask | **1.15.1** (권장) | `com.playgendary.tom` |
| Tomb of the Mask | **1.2.28** | `com.happymagenta.fromcore` |
| Tomb of the Mask: Color | **1.10.57** | `com.playgendary.tombpaint` |

## 필요한 것

1. **Android용 Tomb of the Mask**: 본인이 가진 `.apk`, `.xapk` 또는 `.apkm` 파일.
   빌더는 정확히 다음 두 버전만 받습니다.

   | 버전 | 패키지 | 비고 |
   |---|---|---|
   | **1.15.1** (권장) | `com.playgendary.tom` | 스테이지 550개, 마스크 40개, 벽 스위치 있음 |
   | **1.2.28** | `com.happymagenta.fromcore` | 스테이지 300개, 마스크 16개, 벽 스위치 없음. 패키지에 없는 기능은 숨겨집니다 |

   다른 버전도 빌더에 표시되지만 사용되지는 않습니다(1.26.1 이후 버전은 데이터 일부를 서버에 두고 있습니다).
2. 사용하는 컴퓨터용 **빌더**. [릴리스](https://github.com/entitybtw/totm-psp/releases/latest)에서 받을 수 있습니다.
3. 커스텀 펌웨어가 설치된 PSP 또는 PPSSPP 에뮬레이터.

그 밖에는 아무것도 필요 없습니다. 키도, 추가 프로젝트 파일도, 빌드 중 인터넷 연결도 필요하지 않습니다.

## 빌더

빌더는 변환 도구입니다. 패키지에서 스테이지, 그래픽, 사운드, 폰트, 텍스트, 밸런스 데이터를 읽어 PSP 엔진과 함께 하나의 `EBOOT.PBP`로 묶습니다. 같은 프로그램에 창과 명령줄이 모두 있습니다.

### 다운로드

| 파일 | 시스템 |
|---|---|
| `totm-builder.exe` | Windows 10/11, 64-bit |
| `totm-builder-bin` | Linux x86-64 |
| `totm_builder-<version>-py3-none-any.whl` | Python 3.10+ 가 있는 모든 시스템 (`pip install`) |

각 빌드는 단일 파일이며 추가 설치가 필요 없습니다. Linux에서는 먼저 실행 권한을 주세요 (`chmod +x`). 인수 없이 실행하면 창이 열리고, `build` / `scan` 으로는 터미널에서 동작합니다:

```sh
./totm-builder-bin            # GUI
./totm-builder-bin build      # CLI
./totm-builder-bin --help
```

### 창에서 빌드하기

1. 빌더를 실행합니다(인수 없이 실행하면 창이 열립니다).
2. **Find files**(파일 찾기)를 눌러 패키지가 있는 폴더를 고르거나, 패키지 파일을 직접 고릅니다. 찾은 게임과 버전이 창에 표시됩니다.
3. 선택 사항: 출력 폴더, PSP 메뉴에 표시될 제목, 폴더 이름, 아이콘(`ICON0`, 144×80에 맞춤), 배경(`PIC1`, 480×272에 맞춤)을 바꿀 수 있습니다.
4. **BUILD**(빌드)를 누릅니다. 단계와 진행 상황이 창에 표시되며, 빌드는 보통 1분 안에 끝납니다.
5. **Open folder**(폴더 열기)를 눌러 결과를 확인합니다. `EBOOT.PBP`가 들어 있는 `TombOfTheMask` 폴더가 만들어져 있습니다.

**아이콘과 배경:** **Make them from the game logo** 가 체크되어 있으면(기본값) 빌더가 패키지의 로고를 검은 배경에 놓아 `ICON0` 과 `PIC1` 을 만들고 미리보기를 보여 줍니다. 직접 지정한 이미지가 있으면 그것을 씁니다.

### 명령줄에서 빌드하기

패키지를 폴더에 넣고, 그 폴더에서 다음을 실행합니다.

```sh
totm-builder build
```

또는 파일과 출력 폴더를 지정합니다.

```sh
totm-builder build --apk ~/Downloads/com.playgendary.tom_1.15.1.apk -o ~/psp
```

다른 예:

```sh
totm-builder scan ~/Downloads                 # 폴더 안의 게임 파일 목록 표시
totm-builder build --dir ~/Downloads          # 그 폴더에서 패키지 찾기
totm-builder build --title "TotM" --icon my_icon.png
totm-builder build --no-input -q              # 스크립트용: 아무것도 묻지 않고 결과만 출력
totm-builder gui                              # 창 열기
```

폴더에 사용할 수 있는 패키지가 둘 이상 있으면 빌더가 어느 것을 쓸지 묻습니다(`--no-input`을 쓰면 대신 오류로 끝납니다).

### 모든 옵션

`totm-builder build`:

| 옵션 | 의미 | 기본값 |
|---|---|---|
| `--apk FILE` | 패키지(`.apk` / `.xapk` / `.apkm`) | `--dir`에서 검색 |
| `--dir DIR` | 패키지를 찾을 위치 | 현재 폴더 |
| `-o`, `--out DIR` | 출력 폴더 | 현재 폴더 |
| `--game totm\|color` | 빌드할 게임 | 패키지에 해당하는 게임 |
| `--title TEXT` | PSP 메뉴에 표시될 제목 | `Tomb Of The Mask` |
| `--folder NAME` | `PSP/GAME` 안의 폴더 이름 | `TombOfTheMask` |
| `--icon IMAGE` | `ICON0` 이미지, 144×80에 맞춤 | 게임 로고 |
| `--background IMAGE` | `PIC1` 이미지, 480×272에 맞춤 | 없음 |
| `--engine EBOOT` | 다른 엔진 `EBOOT.PBP` 사용 | 함께 제공되는 엔진 |
| `--data-file` | 데이터를 별도의 `TOTM.DAT`로도 저장(에뮬레이터 테스트용) | 꺼짐 |
| `-v`, `--verbose` | 추출 단계를 모두 표시 | 꺼짐 |
| `-q`, `--quiet` | 오류와 결과 경로만 표시 | 꺼짐 |
| `--no-input` | 아무것도 묻지 않음. 패키지를 찾지 못하면 오류 | 꺼짐 |

그 밖의 명령: `totm-builder scan [DIR]`, `totm-builder gui`, `totm-builder --version`, `totm-builder build --help`.

### 빌더가 하는 일

1. **패키지 확인**: 게임, 버전, 파일이 모두 있는지.
2. **스테이지**: 스토리 스테이지와 아케이드 구간.
3. **사운드와 음악**: 게임의 사운드 뱅크를 디코딩하고 PSP에 맞게 리샘플링합니다.
4. **그래픽, 폰트, 텍스트**: 스프라이트, 타일 아틀라스, 10개 언어의 글리프 폰트를 팔레트가 있는 PSP 텍스처로 변환합니다.
5. **밸런스**: 가격, 파워업, 경험치, 미션, 마스크를 게임의 코드와 데이터에서 읽어 옵니다. 가지고 있는 버전에 없는 기능은 꺼집니다.
6. **패키징**: 아이콘, 제목과 함께 하나의 데이터 파일을 `EBOOT.PBP` 안에 넣습니다.

모든 작업은 임시 폴더에서 이루어지고 끝나면 삭제됩니다. 완성된 `EBOOT.PBP`만 남습니다. 결과물은 본인의 PSP용입니다. 게임 파일이 들어 있으므로 공유하지 마세요.

### 문제 해결

- **"No game file found"(게임 파일을 찾을 수 없음)**: `--dir`이나 `--apk`로 파일을 지정하거나, 창에서 **Find files**를 사용하세요. 분할 패키지는 안에 든 `.apk` 조각 하나가 아니라 `.xapk` / `.apkm` 전체여야 합니다.
- **버전이 목록에 나오지만 사용되지 않음**: 1.15.1과 1.2.28만 지원합니다(위 참고).
- **빌드가 실패함**: `-v`를 붙여 다시 실행하고, 그 출력과 함께 issue를 열어 주세요.

## PSP에 설치하기

`TombOfTheMask` 폴더(안에 `EBOOT.PBP`가 있는 것)를 메모리 스틱의 `PSP/GAME/`에 복사하고 게임 메뉴에서 실행합니다. PPSSPP에서는 그 `EBOOT.PBP`를 엽니다.

## 조작법

| 버튼 | 동작 |
|---|---|
| 방향 패드 | 이동. 메뉴에서는 버튼 사이 이동 |
| X | 누르기. 스테이지에서 X를 두 번 누르면 실드 |
| O | 뒤로. 스테이지에서는 일시 정지 |
| START | 일시 정지 |
| L / R | 메뉴 탭 |
| TRIANGLE | 상자 |
| 아날로그 스틱 | 커서 |

## 세이브와 설정

진행 상황, 코인, 마스크, 설정은 일반 PSP 세이브 데이터로 메모리 스틱에 저장됩니다. **Settings**(설정)에는 다음 항목이 있습니다: 진행 상황 불러오기, 저장, 초기화, 음악, 효과음, 60 fps(끄면 30 fps), 크레딧, 언어(처음에는 영어이며, 버튼을 누를 때마다 10개 언어가 차례로 바뀝니다).

## 진행 상황

**완성되었습니다.** 원작 게임의 모든 화면, 모드, 메커니즘이 이식되었습니다. 스토리 스테이지 550개는 모두 자동 경로 테스트로 클리어되었고, PPSSPP와 실제 PSP-1000에서 처음부터 끝까지 플레이했습니다. PSP 화면 때문에 일부 세부 사항은 일부러 다르게 했습니다(예: 타이틀 화면의 물). 버그와 아이디어는 [이슈 트래커](https://github.com/entitybtw/totm-psp/issues)에 남겨 주세요.

**Tomb of the Mask: Color** 는 같은 저장소의 별도 엔진으로 이식되었습니다. 레벨, 칠하기, 팔레트, 마스크, 부활, 메뉴와 설정이 여러분의 Color 1.10.57 사본으로 동작합니다. 자세히: [docs/COLOR.md](docs/COLOR.md).

## 소스에서 빌드하기

[pspdev](https://github.com/pspdev/pspdev) 툴체인, C 컴파일러, Python 3.10 이상, 그리고 PSP 테스트에는 PPSSPP가 필요합니다.

```sh
python3 -m venv .venv && .venv/bin/pip install -e builder
make engine                  # 엔진만: build/engine/EBOOT.PBP (게임 데이터 없음)
make game APK=<package>      # 빌더를 거친 완전한 게임
make test                    # 호스트 테스트 (규칙, 스테이지, 경제, 빌더)
make test-psp                # 헤드리스 PPSSPP에서 부팅 테스트
```

`APK`는 먼저 `~/totm-assets`에서 찾습니다(`ASSETS_DIR`로 바꿀 수 있습니다).
단독 실행형 빌더 패키지를 만들려면: `builder/packaging/build.sh`.

개발자 문서: [docs/README.md](docs/README.md)(구성과 아키텍처), [docs/BUILDER.md](docs/BUILDER.md)(빌더 상세), [docs/TESTING.md](docs/TESTING.md)(각 테스트와 그 테스트가 증명하는 것).

## 크레딧과 출처

### 게임과 참고 자료

- **[Tomb of the Mask](https://play.google.com/store/apps/details?id=com.playgendary.tom)** (Playgendary): 원작 게임. 스테이지, 그래픽, 폰트, 음악, 효과음, 텍스트는 가지고 있는 Android 릴리스에서 읽어 옵니다.
- **[Tomb of the Mask](https://scratch.mit.edu/projects/996379166)**, **JloAu**의 프로젝트([TurboWarp](https://turbowarp.org/996379166)): 이 이식판이 처음 따랐던 동작, 메뉴, 스토리 흐름.
- **[NumPlay](https://github.com/Mason363/NumPlay)** (**Mason363**, GPL-3.0): `src/arcade/`에 있는 스테이지와 아케이드 규칙.
- **[Funox의 Tomb of the Mask](https://funox.com/en/game/tomb-of-the-mask)** (Unity WebGL 버전): 레이아웃, 팝업, 상점, 상자 룰렛, 화면 전환의 참고 자료.
- **[pg.io의 Tomb of the Mask: Color](https://pg.io/game/totm2)**: Color 이식판의 참고 자료.

### 엔진 (PSP)

- **[pspdev / PSPSDK](https://github.com/pspdev/pspdev)**: 툴체인, SDK 라이브러리(`sceGu`, 오디오, 조작, 전원, RTC), EBOOT 패키징.
- **[stb_vorbis](https://github.com/nothings/stb)** (Sean Barrett, 퍼블릭 도메인 / MIT): 음악 디코더. `tools/vendor/stb_vorbis.c`로 포함되어 있습니다.

### 빌더

- **[UnityPy](https://github.com/K0lb3/UnityPy)** (K0lb3): Android 패키지의 Unity 에셋을 읽습니다.
- **[fmod_toolkit](https://github.com/K0lb3/fmod_toolkit)** (K0lb3, FMOD 라이브러리와 함께 사용): 게임의 FSB5 사운드 뱅크를 디코딩합니다.
- **[Pillow](https://python-pillow.org)**, **[NumPy](https://numpy.org)**: 이미지와 샘플 처리.
- **[python-soundfile](https://github.com/bastibe/python-soundfile)** (libsndfile)과 **[python-soxr](https://github.com/dofuuz/python-soxr)** (libsoxr): 오디오의 Vorbis 인코딩과 리샘플링.
- **[Rich](https://github.com/Textualize/rich)**: 명령줄 출력.
- **[PySide6 / Qt for Python](https://doc.qt.io/qtforpython-6/)**: 빌더 창.
- **[PyInstaller](https://pyinstaller.org)**: 단독 실행형 빌더 패키지.

### 조사와 테스트

- **[PPSSPP](https://www.ppsspp.org)**: 개발과 헤드리스 부팅 테스트(`make test-psp`)에 사용하는 에뮬레이터.

## 라이선스

[GNU GPL v3.0](./LICENSE): 아케이드 규칙이 GPL-3.0 코드에서 왔으므로 이식판 전체가 GPL-3.0입니다. 게임 자체의 파일은 이 라이선스에 포함되지 않으며 여기에서 배포하지 않습니다.

Tomb of the Mask 및 Tomb of the Mask: Color는 각 소유자의 상표이며, 여기서는 이 포트가 지원하는 게임을 가리키기 위해서만 사용됩니다. 권리자께서 우려 사항이 있으시면 [이슈를 열어](https://github.com/entitybtw/totm-psp/issues) 주세요.
