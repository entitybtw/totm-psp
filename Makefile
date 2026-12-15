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
CFLAGS   := -O2 -G0 -Wall -Wextra -Werror -std=gnu11 -Wno-format-truncation \
            -I src -I $(PSPSDK)/include -D_PSP_FW_VERSION=600
LDFLAGS  := -L $(PSPSDK)/lib -Wl,-zmax-page-size=128
LIBS     := -lpspgu -lpspge -lpspdisplay -lpspctrl -lpsprtc -lpspaudio -lpsppower -lpsputility -lm \
            -lpspdebug -lpspnet -lpspnet_apctl
.DEFAULT_GOAL := engine

ARCADE_SRC := $(wildcard src/arcade/*.c)
PLATFORM_SRC := $(wildcard src/platform/*.c)
COMMON_SRC := $(wildcard src/common/*.c)
# the reference Engine port: not used by the game, exercised by test-engine
REF_ENGINE_SRC := src/totm/engine.c src/totm/level.c
ENGINE_SRC := $(filter-out $(REF_ENGINE_SRC),$(wildcard src/totm/*.c)) $(COMMON_SRC) $(PLATFORM_SRC) $(ARCADE_SRC)
ENGINE_HDR := $(wildcard src/platform/*.h src/common/*.h src/totm/*.h src/arcade/*.h)

# ---- the original's balance data (prices, powerups, XP, missions, masks),
# read from the APK once into data/economy (numbers only)
ECONOMY_JSON := data/economy/com.playgendary.tom-1.15.1.json
# host tests link build/economy.c: the reference JSON packed exactly as the
# builder packs the APK's, loaded before main()
build/economy.c: $(ECONOMY_JSON) builder/totm_builder/totm/economy.py
	@mkdir -p build
	python3 -m totm_builder economy $(ECONOMY_JSON) $@
.PHONY: economy
economy:
	$(PYTHON) -m totm_builder economy "$(APK)" $(ECONOMY_JSON)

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
	$(PYTHON) -m totm_builder extract "$(APK)" build
	$(PYTHON) -m totm_builder build --engine build/engine/EBOOT.PBP --apk "$(APK)" \
	  --out build --folder test --data-file -q

# ---- Tomb of the Mask: Color: its data container (docs/COLOR.md)
COLOR_APK ?= $(firstword $(wildcard $(ASSETS_DIR)/*color*.xapk))
.PHONY: color-data color-data-fan
color-data:
	@mkdir -p build/color
	$(PYTHON) -m totm_builder color-data "$(COLOR_APK)" build/color/COLOR.DAT
color-data-fan:
	@mkdir -p build/color
	$(PYTHON) -m totm_builder color-data "$(COLOR_APK)" build/color/COLOR_FAN.DAT --fan-translations

# ---- host tests
TEST_PAK := build/TombOfTheMask/game.pak
TEST_SECTIONS := build/TombOfTheMask/sections.bin
.PHONY: test test-levels test-arcade test-engine test-stages test-story test-view test-anylevel \
        test-tiles test-audit test-switch test-ball test-economy test-builder test-apk-versions
test: test-levels test-arcade test-engine test-stages test-story test-view test-anylevel \
      test-tiles test-audit test-switch test-ball test-economy test-builder

# One compile line for every host test (items 26, 28, 29): gnu11, warnings,
# sanitizers. ASan+UBSan by default; the route-search bots get UBSan only,
# since ASan's shadow memory would multiply their BFS (~16.8 KB a node).
HOST_CFLAGS := -std=gnu11 -Wall -Wextra -Wno-unused-function -Wno-format-truncation \
               -I test/stubs -I src -I test -fno-sanitize-recover=undefined
HOST_SAN    := -O1 -g -fsanitize=address,undefined
HOST_UBSAN  := -O2 -g -fsanitize=undefined
export ASAN_OPTIONS := detect_leaks=0
# $(call host_test,<name>,<sources>,<san flags>): build build/<name>
host_test = $(HOST_CC) $(HOST_CFLAGS) $(3) $(2) -lm -o build/$(1)
ARCADE_TEST_SRC := $(ARCADE_SRC) build/economy.c
STAGE_TEST_SRC := $(ARCADE_TEST_SRC) src/common/pak.c

test-levels:
	python3 tools/test_android_levels.py
test-arcade: $(TEST_SECTIONS) build/economy.c
	$(call host_test,arcade-test,test/arcade_test.c $(ARCADE_TEST_SRC),$(HOST_UBSAN))
	./build/arcade-test $(TEST_SECTIONS)
# every arcade section climbed by the bot (long: minutes; not part of make test)
test-sections: $(TEST_SECTIONS) build/economy.c
	$(call host_test,sections-bot,test/sections_bot_test.c $(ARCADE_TEST_SRC),$(HOST_UBSAN))
	./build/sections-bot $(TEST_SECTIONS)
test-engine: $(TEST_PAK)
	$(call host_test,engine-levels-test,test/engine_levels_test.c $(REF_ENGINE_SRC) src/totm/sval.c src/common/pak.c,$(HOST_SAN))
	./build/engine-levels-test $(TEST_PAK)
test-stages: $(TEST_PAK) build/economy.c
	$(call host_test,stage-bot,test/stage_bot_test.c $(STAGE_TEST_SRC),$(HOST_UBSAN))
	./build/stage-bot $(TEST_PAK)
# every story stage clearable on the real rules by a route search (~1 min, up to ~2.5 GB: do not run in parallel)
test-story: $(TEST_PAK) build/economy.c
	$(call host_test,story-bot,test/story_bot_test.c $(STAGE_TEST_SRC),$(HOST_UBSAN))
	./build/story-bot $(TEST_PAK)
# every sprite name arcade_view.c asks for (all stages + arcade runs) must exist in res.pak
test-view: $(TEST_PAK) $(TEST_SECTIONS) build/economy.c build/test/TOTM.DAT
	python3 -c "import struct,sys; from totm_builder import container; r=container.unpack(open(sys.argv[1],'rb').read())['res.pak']; n=struct.unpack_from('<I',r,8)[0]; print('\\n'.join(r[16+i*56:16+i*56+40].split(b'\\0')[0].decode() for i in range(n)))" build/test/TOTM.DAT > build/res-sprites.txt
	$(call host_test,view-test,test/view_sprites_test.c src/common/arcade_view.c $(STAGE_TEST_SRC),$(HOST_UBSAN))
	./build/view-test $(TEST_PAK) $(TEST_SECTIONS) build/res-sprites.txt
# any level data (other versions, Color, unknown tile values, random grids) loads and plays without a memory error
# extra paks: make test-anylevel ANYLEVEL_PAKS="build/TombOfTheMaskColor/game.pak"
test-anylevel: $(TEST_PAK) build/economy.c
	$(call host_test,anylevel-test,test/anylevel_test.c src/common/arcade_view.c $(STAGE_TEST_SRC),$(HOST_SAN))
	./build/anylevel-test $(TEST_PAK) $(ANYLEVEL_PAKS)
test-tiles: $(TEST_PAK) build/economy.c
	$(call host_test,stage-tiles,test/stage_tiles_test.c $(STAGE_TEST_SRC),$(HOST_SAN))
	./build/stage-tiles $(TEST_PAK)
test-audit: $(TEST_PAK) build/economy.c
	$(call host_test,stage-audit,test/stage_audit_test.c $(STAGE_TEST_SRC),$(HOST_SAN))
	./build/stage-audit $(TEST_PAK)
test-switch: $(TEST_PAK) build/economy.c
	$(call host_test,switch-test,test/switch_test.c $(STAGE_TEST_SRC),$(HOST_SAN))
	./build/switch-test $(TEST_PAK)
test-ball: $(TEST_PAK) build/economy.c
	$(call host_test,ball-test,test/ball_test.c $(STAGE_TEST_SRC),$(HOST_SAN))
	./build/ball-test $(TEST_PAK)
test-economy: build/economy.c
	$(call host_test,economy-test,test/economy_test.c $(ARCADE_TEST_SRC),$(HOST_SAN) -Werror)
	./build/economy-test
	@if [ -n "$(APK)" ] && [ -x $(PYTHON) ]; then \
	  $(PYTHON) -m totm_builder economy "$(APK)" build/economy-check.json >/dev/null && \
	  python3 -c "import json,sys; a=json.load(open(sys.argv[1])); b=json.load(open(sys.argv[2])); sys.exit(0 if a==b else 'data/economy JSON differs from a fresh extraction')" build/economy-check.json $(ECONOMY_JSON) && \
	  echo "economy JSON matches $(APK)"; \
	else echo "skip APK cross-check (no APK or .venv)"; fi
test-builder:
	$(PYTHON) -m unittest discover -s test -p 'builder_test.py' -v
test-apk-versions:
	$(PYTHON) test/apk_versions_check.py

# ---- Tomb of the Mask: Color, the second engine (docs/COLOR.md): its own ELF/EBOOT and save,
# the shared platform layer and the TotM rules (src/arcade/), never the TotM front end
# Color links without pak.c (TotM story data reader).
COLOR_SRC := $(wildcard src/color/*.c) $(filter-out src/common/pak.c,$(COMMON_SRC)) \
             $(PLATFORM_SRC) $(ARCADE_SRC)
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
.PHONY: engine-color test-color test-psp-color test-psp-color-lang test-psp-color-fan
engine-color: build/color/EBOOT.PBP
# host test: every stage of the user's package loads, plays and counts its paint (needs make color-data)
test-color: build/color/COLOR.DAT
	$(call host_test,color-game-test,test/color_game_test.c src/color/game.c $(ARCADE_SRC),$(HOST_SAN))
	./build/color-game-test build/color/COLOR.DAT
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
# the Color boot test in another language (TEST_LANG=de|ja|ko|zh-CHT|ru|...): fan translations, needs make color-data-fan
build/color/test-fan/boot-test-lang.elf: $(COLOR_SRC) $(COLOR_HDR) Makefile FORCE
	@mkdir -p $(@D)
	$(CC) $(CFLAGS) $(LDFLAGS) -DCOLOR_BOOT_TEST '-DCOLOR_TEST_LANG="$(TEST_LANG)"' $(COLOR_SRC) $(LIBS) -o $@ && psp-fixup-imports $@
test-psp-color-lang: build/color/test-fan/boot-test-lang.elf build/color/test-fan/COLOR.DAT
	PPSSPPHeadless $< --timeout=30 > build/color/test-fan/boot-test-lang.log
	grep -qx 'COLOR_BOOT_PASS' build/color/test-fan/boot-test-lang.log
	grep -qx 'COLOR_LANG $(TEST_LANG)' build/color/test-fan/boot-test-lang.log
	! grep -q 'TIMEOUT' build/color/test-fan/boot-test-lang.log
# the fan translation (uk) in the Color boot test: needs build/color/COLOR_FAN.DAT (make color-data-fan)
build/color/test-fan/boot-test.elf: $(COLOR_SRC) $(COLOR_HDR) Makefile FORCE
	@mkdir -p $(@D)
	$(CC) $(CFLAGS) $(LDFLAGS) -DCOLOR_BOOT_TEST -DCOLOR_TEST_LANG=\"uk\" $(COLOR_SRC) $(LIBS) -o $@ && psp-fixup-imports $@
build/color/test-fan/COLOR.DAT: build/color/COLOR_FAN.DAT
	@mkdir -p $(@D)
	cp $< $@
test-psp-color-fan: build/color/test-fan/boot-test.elf build/color/test-fan/COLOR.DAT
	PPSSPPHeadless $< --timeout=30 > build/color/test-fan/boot-test.log
	grep -qx 'COLOR_BOOT_PASS' build/color/test-fan/boot-test.log
	grep -qx 'COLOR_LANG uk' build/color/test-fan/boot-test.log
	! grep -q 'TIMEOUT' build/color/test-fan/boot-test.log
build/color/COLOR_FAN.DAT:
	@echo 'run: make color-data-fan COLOR_APK=<color.xapk>' >&2; exit 1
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
