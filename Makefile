# Tomb of the Mask PSP: the engine (src/) and its tests.
#
#   make engine             -> build/engine/EBOOT.PBP (the engine alone, no game data)
#   make game APK=<tom.apk>
#                           -> build/game/TombOfTheMask/EBOOT.PBP (complete, via the builder)
#   make test               host tests (need build/TombOfTheMask, see test-data)
#   make test-psp           PPSSPPHeadless boot test (needs build/test/TOTM.DAT)
#   make engine-color / game-color COLOR_APK=<color.xapk>
#                           -> the Color engine / build/game-color/TombOfTheMaskColor/EBOOT.PBP
#   make builder-dist       builder packages for this OS (builder/packaging)
#
# Game files (APK/XAPK/APKM, extracted data) are the user's own and are
# never committed: everything generated goes to build/.

PSPDEV   ?= $(HOME)/pspdev
HOST_CC  ?= cc
PYTHON   ?= .venv/bin/python
export PYTHONPATH := $(CURDIR)/builder
# The user's own copies live outside the repository by default; the repository
# root is still accepted as a fallback.
ASSETS_DIR ?= $(HOME)/totm-assets
APK      ?= $(firstword $(wildcard $(ASSETS_DIR)/com.playgendary.tom_*.apk) \
                       $(wildcard $(ASSETS_DIR)/*.apk) \
                       $(wildcard com.playgendary.tom_*.apk))
PSPSDK   := $(PSPDEV)/psp/sdk
CC       := $(PSPDEV)/bin/psp-gcc
CFLAGS   := -O2 -G0 -Wall -Wextra -Wno-unused-parameter -std=gnu11 -Wno-format-truncation \
            -I src -I $(PSPSDK)/include -D_PSP_FW_VERSION=600
LDFLAGS  := -L $(PSPSDK)/lib -Wl,-zmax-page-size=128
LIBS     := -lpspgu -lpspge -lpspdisplay -lpspctrl -lpsprtc -lpspaudio -lpsppower -lm \
            -lpspdebug -lpspnet -lpspnet_apctl
.DEFAULT_GOAL := engine

ARCADE_SRC := src/arcade/game.c src/arcade/world.c src/arcade/player.c \
              src/arcade/things.c src/arcade/progress.c src/arcade/data.c src/arcade/economy.c
ENGINE_SRC := src/totm/main.c src/totm/app.c src/totm/arcade_mode.c src/common/arcade_view.c src/common/draw.c src/totm/engine.c \
              src/common/lang.c src/totm/level.c src/common/res.c src/totm/story.c \
              src/totm/sval.c src/common/ui.c src/common/mask.c src/platform/data.c src/platform/gfx.c src/platform/system.c src/platform/sfx.c src/common/pak.c src/platform/audio.c src/platform/music.c $(ARCADE_SRC)
ENGINE_HDR := $(wildcard src/platform/*.h src/common/*.h src/totm/*.h src/arcade/*.h)

# ---- the original's balance data (prices, powerups, XP, missions, masks),
# read from the APK once into data/economy (numbers only)
ECONOMY_JSON := data/economy/com.playgendary.tom-1.15.1.json
# host tests link build/economy.c: the reference JSON packed exactly as the
# builder packs the APK's, loaded before main()
build/economy.c: $(ECONOMY_JSON) builder/totm_builder/economy.py
	@mkdir -p build
	python3 builder/totm_builder/economy.py $(ECONOMY_JSON) $@
.PHONY: economy
economy:
	$(PYTHON) builder/totm_builder/economy.py "$(APK)" $(ECONOMY_JSON)

# ---- the engine: one PRX, the game data comes from the builder at run time
build/engine/TombOfTheMask.elf: $(ENGINE_SRC) $(ENGINE_HDR) Makefile
	@mkdir -p $(@D)
	$(CC) $(CFLAGS) $(LDFLAGS) $(ENGINE_SRC) $(LIBS) -o $@
	psp-fixup-imports $@
build/engine/TombOfTheMask.stripped.elf: build/engine/TombOfTheMask.elf
	psp-strip $< -o $@
build/engine/EBOOT.PBP: build/engine/TombOfTheMask.stripped.elf
	mksfoex 'Tomb Of The Mask' $(@D)/PARAM.SFO
	pack-pbp $@ $(@D)/PARAM.SFO NULL NULL NULL NULL NULL $< NULL
.PHONY: engine game
engine: build/engine/EBOOT.PBP

game: build/engine/EBOOT.PBP
	$(PYTHON) -m totm_builder build --engine build/engine/EBOOT.PBP --apk "$(APK)" \
	  --out build/game

# ---- test data: the APK's levels and sections, and the full data container
.PHONY: test-data
test-data: build/engine/EBOOT.PBP
	$(PYTHON) builder/totm_builder/totm_extract.py "$(APK)" build
	$(PYTHON) -m totm_builder build --engine build/engine/EBOOT.PBP --apk "$(APK)" \
	  --out build --folder test --data-file -q

# ---- Tomb of the Mask: Color: its data container (docs/COLOR.md)
COLOR_APK ?= $(firstword $(wildcard $(ASSETS_DIR)/*color*.xapk))
.PHONY: color-data
color-data:
	@mkdir -p build/color
	$(PYTHON) builder/totm_builder/color.py "$(COLOR_APK)" build/color/COLOR.DAT

# ---- host tests
TEST_PAK := build/TombOfTheMask/game.pak
TEST_SECTIONS := build/TombOfTheMask/sections.bin
.PHONY: test test-levels test-arcade test-engine test-stages test-story test-view test-anylevel \
        test-tiles test-audit test-switch test-ball test-economy test-builder test-apk-versions
test: test-levels test-arcade test-engine test-stages test-story test-view test-anylevel \
      test-tiles test-audit test-switch test-ball test-economy test-builder

test-levels:
	python3 tools/test_android_levels.py
test-arcade: $(TEST_SECTIONS) build/economy.c
	$(HOST_CC) -std=c11 -O2 -Wall -Wextra -Wno-unused-function -I src -I test test/arcade_test.c $(ARCADE_SRC) build/economy.c -o build/arcade-test
	./build/arcade-test $(TEST_SECTIONS)
# every arcade section climbed by the bot (long: minutes; not part of make test)
test-sections: $(TEST_SECTIONS) build/economy.c
	$(HOST_CC) -std=c11 -O2 -Wall -Wextra -Wno-unused-function -I src -I test test/sections_bot_test.c $(ARCADE_SRC) build/economy.c -o build/sections-bot
	./build/sections-bot $(TEST_SECTIONS)
test-engine: $(TEST_PAK)
	$(HOST_CC) -std=gnu11 -O2 -Wall -Wextra -Wno-format-truncation -I test/stubs -I src test/engine_levels_test.c src/totm/engine.c src/totm/sval.c src/totm/level.c src/common/pak.c -lm -o build/engine-levels-test
	./build/engine-levels-test $(TEST_PAK)
test-stages: $(TEST_PAK) build/economy.c
	$(HOST_CC) -std=gnu11 -O2 -w -I test/stubs -I src -I test test/stage_bot_test.c $(ARCADE_SRC) build/economy.c src/common/pak.c -o build/stage-bot
	./build/stage-bot $(TEST_PAK)
# every story stage clearable on the real rules by a route search (~1 min, up to ~2.5 GB: do not run in parallel)
test-story: $(TEST_PAK) build/economy.c
	$(HOST_CC) -std=gnu11 -O2 -Wall -Wextra -Wno-unused-function -I test/stubs -I src -I test test/story_bot_test.c $(ARCADE_SRC) build/economy.c src/common/pak.c -o build/story-bot
	./build/story-bot $(TEST_PAK)
# every sprite name arcade_view.c asks for (all stages + arcade runs) must exist in res.pak
test-view: $(TEST_PAK) $(TEST_SECTIONS) build/economy.c build/test/TOTM.DAT
	python3 -c "import struct,sys; sys.path.insert(0,'builder/totm_builder'); import container; r=container.unpack(open(sys.argv[1],'rb').read())['res.pak']; n=struct.unpack_from('<I',r,8)[0]; print('\\n'.join(r[16+i*56:16+i*56+40].split(b'\\0')[0].decode() for i in range(n)))" build/test/TOTM.DAT > build/res-sprites.txt
	$(HOST_CC) -std=gnu11 -O2 -w -I test/stubs -I src -I test test/view_sprites_test.c src/common/arcade_view.c $(ARCADE_SRC) build/economy.c src/common/pak.c -lm -o build/view-test
	./build/view-test $(TEST_PAK) $(TEST_SECTIONS) build/res-sprites.txt
# any level data (other versions, Color, unknown tile values, random grids) loads and plays without a memory error
# extra paks: make test-anylevel ANYLEVEL_PAKS="build/TombOfTheMaskColor/game.pak"
test-anylevel: $(TEST_PAK) build/economy.c
	$(HOST_CC) -std=gnu11 -O1 -g -w -fsanitize=address,undefined -fno-sanitize-recover=undefined -I test/stubs -I src -I test test/anylevel_test.c src/common/arcade_view.c $(ARCADE_SRC) build/economy.c src/common/pak.c -lm -o build/anylevel-test
	ASAN_OPTIONS=detect_leaks=0 ./build/anylevel-test $(TEST_PAK) $(ANYLEVEL_PAKS)
test-tiles: $(TEST_PAK) build/economy.c
	$(HOST_CC) -std=gnu11 -O2 -w -I test/stubs -I src -I test test/stage_tiles_test.c $(ARCADE_SRC) build/economy.c src/common/pak.c -o build/stage-tiles
	./build/stage-tiles $(TEST_PAK)
test-audit: $(TEST_PAK) build/economy.c
	$(HOST_CC) -std=gnu11 -O2 -w -I test/stubs -I src -I test test/stage_audit_test.c $(ARCADE_SRC) build/economy.c src/common/pak.c -o build/stage-audit
	./build/stage-audit $(TEST_PAK)
test-switch: $(TEST_PAK) build/economy.c
	$(HOST_CC) -std=gnu11 -O2 -Wall -Wextra -I test/stubs -I src -I test test/switch_test.c $(ARCADE_SRC) build/economy.c src/common/pak.c -o build/switch-test
	./build/switch-test $(TEST_PAK)
test-ball: $(TEST_PAK) build/economy.c
	$(HOST_CC) -std=gnu11 -O2 -Wall -Wextra -I test/stubs -I src -I test test/ball_test.c $(ARCADE_SRC) build/economy.c src/common/pak.c -o build/ball-test
	./build/ball-test $(TEST_PAK)
test-economy: build/economy.c
	$(HOST_CC) -std=c11 -O2 -Wall -Wextra -Werror -I src test/economy_test.c $(ARCADE_SRC) build/economy.c -o build/economy-test
	./build/economy-test
	@if [ -n "$(APK)" ] && [ -x $(PYTHON) ]; then \
	  $(PYTHON) builder/totm_builder/economy.py "$(APK)" build/economy-check.json >/dev/null && \
	  python3 -c "import json,sys; a=json.load(open(sys.argv[1])); b=json.load(open(sys.argv[2])); sys.exit(0 if a==b else 'data/economy JSON differs from a fresh extraction')" build/economy-check.json $(ECONOMY_JSON) && \
	  echo "economy JSON matches $(APK)"; \
	else echo "skip APK cross-check (no APK or .venv)"; fi
test-builder:
	$(PYTHON) -m unittest discover -s test -p 'builder_test.py' -v
test-apk-versions:
	$(PYTHON) test/apk_versions_check.py

# ---- Tomb of the Mask: Color, the second engine (docs/COLOR.md): its own ELF/EBOOT and save,
# the shared platform layer and the TotM rules (src/arcade/), never the TotM front end
COLOR_SRC := src/color/main.c src/color/game.c src/color/hud.c src/common/arcade_view.c src/common/ui.c src/common/lang.c src/common/mask.c src/common/draw.c \
             src/common/res.c src/platform/data.c src/platform/gfx.c src/platform/system.c src/platform/sfx.c src/platform/audio.c src/platform/music.c $(ARCADE_SRC)
COLOR_HDR := $(wildcard src/color/*.h) $(ENGINE_HDR)
build/color/TombOfTheMaskColor.elf: $(COLOR_SRC) $(COLOR_HDR) Makefile
	@mkdir -p $(@D)
	$(CC) $(CFLAGS) $(LDFLAGS) $(COLOR_SRC) $(LIBS) -o $@
	psp-fixup-imports $@
build/color/TombOfTheMaskColor.stripped.elf: build/color/TombOfTheMaskColor.elf
	psp-strip $< -o $@
build/color/EBOOT.PBP: build/color/TombOfTheMaskColor.stripped.elf
	mksfoex 'Tomb Of The Mask: Color' $(@D)/PARAM.SFO
	pack-pbp $@ $(@D)/PARAM.SFO NULL NULL NULL NULL NULL $< NULL
.PHONY: engine-color test-color test-psp-color
engine-color: build/color/EBOOT.PBP
# host test: every stage of the user's package loads, plays and counts its paint (needs make color-data)
test-color: build/color/COLOR.DAT
	$(HOST_CC) -std=gnu11 -O1 -g -Wall -fsanitize=address,undefined -fno-sanitize-recover=undefined -I test/stubs -I src \
	  test/color_game_test.c src/color/game.c $(ARCADE_SRC) -lm -o build/color-game-test
	ASAN_OPTIONS=detect_leaks=0 ./build/color-game-test build/color/COLOR.DAT
# PPSSPPHeadless boot test: COLOR.DAT next to the test ELF, a scripted walk, COLOR_BOOT_PASS
build/color/test/boot-test.elf: $(COLOR_SRC) $(COLOR_HDR) Makefile
	@mkdir -p $(@D)
	$(CC) $(CFLAGS) $(LDFLAGS) -DCOLOR_BOOT_TEST $(COLOR_SRC) $(LIBS) -o $@ && psp-fixup-imports $@
build/color/test/COLOR.DAT: build/color/COLOR.DAT
	@mkdir -p $(@D)
	cp $< $@
test-psp-color: build/color/test/boot-test.elf build/color/test/COLOR.DAT
	PPSSPPHeadless $< --timeout=30 > build/color/test/boot-test.log
	grep -qx 'COLOR_BOOT_PASS' build/color/test/boot-test.log
	! grep -q 'TIMEOUT' build/color/test/boot-test.log
build/color/COLOR.DAT:
	@echo 'run: make color-data COLOR_APK=<color.xapk>' >&2; exit 1
# the complete EBOOT from the builder (CLI), the data in DATA.PSAR
.PHONY: game-color test-eboot-color
game-color: build/color/EBOOT.PBP
	$(PYTHON) -m totm_builder build --game color --engine build/color/EBOOT.PBP --apk "$(COLOR_APK)" \
	  --out build/game-color
# the boot-test ELF packed by the builder, booted the way the PSP does: data from DATA.PSAR, COLOR_BOOT_PASS
build/color/eboot-test/EBOOT.PBP: build/color/test/boot-test.elf
	@mkdir -p $(@D)
	psp-strip $< -o $(@D)/boot-test.stripped.elf
	mksfoex 'Tomb Of The Mask: Color' $(@D)/PARAM.SFO
	pack-pbp $(@D)/engine.pbp $(@D)/PARAM.SFO NULL NULL NULL NULL NULL $(@D)/boot-test.stripped.elf NULL
	$(PYTHON) -m totm_builder build --game color --engine $(@D)/engine.pbp --apk "$(COLOR_APK)" \
	  --out build/color --folder eboot-test -q
test-eboot-color: build/color/eboot-test/EBOOT.PBP
	PPSSPPHeadless $< --timeout=30 > build/color/eboot-test/eboot.log 2>&1 || true
	grep -q 'DATA from EBOOT.PBP' build/color/eboot-test/eboot.log
	grep -qx 'COLOR_BOOT_PASS' build/color/eboot-test/eboot.log

# ---- PPSSPPHeadless boot test: a scripted run through the screens; the data
# is build/test/TOTM.DAT (make test-data), placed next to the test ELF
BOOT_TEST = $(CC) $(CFLAGS) $(LDFLAGS) -DTOTM_BOOT_TEST $(1) $(ENGINE_SRC) $(LIBS) -o $@ && psp-fixup-imports $@
build/test/boot-test.elf: $(ENGINE_SRC) $(ENGINE_HDR) Makefile
	@mkdir -p $(@D)
	$(call BOOT_TEST,)
build/test/boot-test-lang.elf: $(ENGINE_SRC) $(ENGINE_HDR) Makefile FORCE
	@mkdir -p $(@D)
	$(call BOOT_TEST,'-DTOTM_TEST_LANG="$(TEST_LANG)"')
.PHONY: test-psp test-lang FORCE
FORCE:
test-psp: build/test/boot-test.elf build/test/TOTM.DAT
	PPSSPPHeadless $< --timeout=30 > build/test/boot-test.log
	grep -qx 'TOTM_BOOT_PASS' build/test/boot-test.log
	! grep -q 'TIMEOUT' build/test/boot-test.log
# boot-test frame dumps byte for byte against a reference (test/frames.sh):
# frames-ref records it, frames-cmp checks a refactor changed no pixel
.PHONY: frames-ref frames-cmp
frames-ref frames-cmp: build/test/TOTM.DAT build/color/test/COLOR.DAT
	MAKE='$(MAKE)' test/frames.sh $(@:frames-%=%)
# the boot test with the UI in another language (TEST_LANG=ru|ja|ko|...)
test-lang: build/test/boot-test-lang.elf build/test/TOTM.DAT
	PPSSPPHeadless $< --timeout=30 > build/test/boot-test-lang.log
	grep -qx 'TOTM_BOOT_PASS' build/test/boot-test-lang.log
	! grep -q 'TIMEOUT' build/test/boot-test-lang.log
build/test/TOTM.DAT:
	@echo 'run: make test-data APK=<tom.apk>' >&2; exit 1
# the engine EBOOT with the data in it, booted the way the PSP does
.PHONY: test-eboot
test-eboot: build/test/EBOOT.PBP
	PPSSPPHeadless $< --timeout=15 > build/test/eboot.log 2>&1 || true
	! grep -qi 'game data is missing' build/test/eboot.log

# ---- the builder's packages for this OS -> dist/
.PHONY: builder-dist
builder-dist: build/engine/EBOOT.PBP build/color/EBOOT.PBP
	builder/packaging/build.sh

.PHONY: clean
clean:
	rm -rf build dist

# ---- which res.pak sprites the scripted boot run draws
.PHONY: usage
usage: build/test/TOTM.DAT
	$(CC) $(CFLAGS) $(LDFLAGS) -DTOTM_BOOT_TEST -DTOTM_USAGE $(ENGINE_SRC) $(LIBS) -o build/test/usage.elf
	psp-fixup-imports build/test/usage.elf
	PPSSPPHeadless build/test/usage.elf --timeout=40 > build/test/usage.log
	@echo "sprites drawn: $$(grep -c '^USE C' build/test/usage.log)  (list: grep ^USE build/test/usage.log)"
