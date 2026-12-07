# SPDX-License-Identifier: GPL-2.0-or-later
# Copyright (C) 2026 fuujii256 - webBlueMSX+ https://github.com/fuujii256/WebBlueMSX-Plus
# blueMSX+ Web — Emscripten build.
#
#   make            build dist/ (index.html + bluemsx.js/.wasm/.data)
#   make serve      build and serve dist/ on http://localhost:8000
#   make clean
#
# Requires emsdk activated in PATH (emcc). See README.md.

EMCC ?= emcc
EMXX ?= em++
PYTHON ?= python3

BLUE := external/blueMSX-plus/blueMSX
BUILD := build
DIST := dist

# Defines adapted from the MSVC Release configuration (minus WIN32/WINDOWS),
# plus SINGLE_THREADED: the emulator runs on the browser main thread and
# yields via Asyncify at sync points (GitHub Pages cannot set COOP/COEP,
# so pthreads/SharedArrayBuffer are unavailable).
DEFINES := OLD_Y8950 NOCRYPT NOUNCRYPT NO_ASM NDEBUG NARROW SOUND DISK \
           PROPERTIES_LOCAL_INI_FILE USE_PACKET_FS LSB_FIRST SINGLE_THREADED

INCLUDE_SUBDIRS := Bios Board Theme Utils Emulator BuildInfo Common IoDevice \
                   Resources SoundChips Unzip VideoChips VideoRender Z80 \
                   Language Memory TinyXML Arch Media Debugger Control Input
INCLUDES := $(foreach d,$(INCLUDE_SUBDIRS),-I$(BLUE)/Src/$(d)) -I$(BLUE)/Src -Isrc/shim

CFLAGS := -O2 -w \
          $(foreach d,$(DEFINES),-D$(d)) $(INCLUDES) \
          -include src/shim/compat.h \
          -Wno-error=incompatible-function-pointer-types \
          -Wno-error=implicit-function-declaration \
          -Wno-error=implicit-int \
          -sUSE_SDL=2
CXXFLAGS := $(CFLAGS) -std=c++20 -Wno-error=c++11-narrowing

# Asyncify: boardRun() is a blocking loop; WaitForSync suspends the WASM
# stack to yield to the browser (rAF pacing + input + audio callbacks).
LDFLAGS := -O2 -sUSE_SDL=2 \
           -sASYNCIFY=1 -sASYNCIFY_STACK_SIZE=1048576 \
           -sSTACK_SIZE=4194304 \
           -sALLOW_MEMORY_GROWTH=1 -sINITIAL_MEMORY=134217728 \
           -sENVIRONMENT=web \
           -sEXPORTED_FUNCTIONS=_main,_webInsertMedia,_malloc,_free \
           -sEXPORTED_RUNTIME_METHODS=ccall,FS \
           -sFORCE_FILESYSTEM=1

# Data preloaded into MEMFS: default machine (turbo R C-BIOS), shared ROMs
# it references, and the MSX ROM database for cartridge type detection.
# C-BIOS and KANJI.rom are freely distributable (see their license files in
# the submodule); no copyrighted BIOS/game ROMs are included.
PRELOAD := \
  --preload-file "$(BLUE)/ReleaseFiles/Machines/MSXturboR - C-BIOS@/Machines/MSXturboR - C-BIOS" \
  --preload-file "$(BLUE)/ReleaseFiles/Machines/Shared Roms@/Machines/Shared Roms" \
  --preload-file "$(BLUE)/ReleaseFiles/Databases/msxromdb.xml@/Databases/msxromdb.xml"

include build/sources.mk

PLATFORM_SOURCES := $(wildcard src/platform/*.c)
OBJECTS := $(patsubst %.c,$(BUILD)/obj/%.o,$(filter %.c,$(CORE_SOURCES) $(PLATFORM_SOURCES))) \
           $(patsubst %.cpp,$(BUILD)/obj/%.o,$(filter %.cpp,$(CORE_SOURCES)))

.PHONY: all serve clean patches
# License texts served next to the player (linked from its footer).
LICENSE_PAGES := $(DIST)/licenses/index.html $(DIST)/licenses/GPL-2.0.txt                  $(DIST)/licenses/THIRD-PARTY-NOTICES.txt $(DIST)/licenses/Apache-2.0.txt

all: $(DIST)/index.html $(DIST)/bluemsx.js $(LICENSE_PAGES)

build/sources.mk: tools/gen_sources.py external/blueMSX-plus/blueMSX/Make/msvc2022/blueMSX.vcxproj
	$(PYTHON) tools/gen_sources.py

patches:
	@sh tools/apply_patches.sh

$(BUILD)/obj/%.o: %.c | patches
	@mkdir -p $(dir $@)
	@echo "  CC  $<"
	@$(EMCC) $(CFLAGS) -c $< -o $@

$(BUILD)/obj/%.o: %.cpp | patches
	@mkdir -p $(dir $@)
	@echo "  CXX $<"
	@$(EMXX) $(CXXFLAGS) -c $< -o $@

$(DIST)/bluemsx.js: $(OBJECTS)
	@mkdir -p $(DIST)
	$(EMXX) $(OBJECTS) -o $@ $(LDFLAGS) $(PRELOAD)

$(DIST)/index.html: web/index.html
	@mkdir -p $(DIST)
	cp $< $@

$(DIST)/licenses/index.html: web/licenses.html
	@mkdir -p $(dir $@)
	cp $< $@

$(DIST)/licenses/GPL-2.0.txt: LICENSE
	@mkdir -p $(dir $@)
	cp $< $@

$(DIST)/licenses/%.txt: %.txt
	@mkdir -p $(dir $@)
	cp $< $@

$(DIST)/licenses/Apache-2.0.txt: licenses/Apache-2.0.txt
	@mkdir -p $(dir $@)
	cp $< $@

serve: all
	cd $(DIST) && $(PYTHON) -m http.server 8000

# Headless boot check: same objects linked for Node, run with
# WEBMSX_DEBUG=1 to log frame checksums (see src/platform/arch_video.c).
# SDL video/audio fall back to dummy drivers under Node; this verifies
# WASM instantiation, machine creation, C-BIOS boot and frame output,
# not real browser rendering/audio/input. tools/headless-pre.js adds
# the WEBMSX_TEST_ROM media-insertion hook (Node only).
NODE_LDFLAGS := $(filter-out -sENVIRONMENT=web,$(LDFLAGS)) -sENVIRONMENT=node \
                --pre-js tools/headless-pre.js

$(BUILD)/node/bluemsx-node.js: $(OBJECTS) tools/headless-pre.js
	@mkdir -p $(dir $@)
	$(EMXX) $(OBJECTS) -o $@ $(NODE_LDFLAGS) $(PRELOAD)

node-test: $(BUILD)/node/bluemsx-node.js
	cd $(BUILD)/node && WEBMSX_HEADLESS=1 WEBMSX_DEBUG=1 timeout 20 node bluemsx-node.js || true

# Phase 2 V9968 check: self-made probe ROM (P#4 presence, S#1 ID,
# VRAM banks 0/1/15, SCREEN 7 pattern) inserted through the same
# webInsertMedia path as drag & drop, with and without the default
# V9968 cartridge. Asserts on the frame debug log; see
# tools/run_v9968_test.py for exactly what is and is not proven.
v9968-test: $(BUILD)/node/bluemsx-node.js
	$(PYTHON) tools/run_v9968_test.py

clean:
	rm -rf $(BUILD)/obj $(DIST)
