# Shared Dreamcast build for every example and game.
#
# A project Makefile sets what differs, then includes this file:
#
#   BAKE = 1                       # bake vertex lighting (AO, shadows) into levels
#   ENGINE_EXTRA = dc_audio        # engine modules beyond the default set
#   SRCS = src/main.c src/game.c   # sources (default: main.c)
#   DEFINES = -DMY_FLAG            # defines for the project's own sources
#   include ../../mk/example.mk
#
# make           convert assets into pc/ and build build/<name>/<name>.elf
# make run       send the ELF with dc-tool, serving pc/ as /pc
# make flycast   build the disc image and open it in Flycast
# make testcast  open the ELF in testcast, serving pc/ as /pc: no disc needed
# make disc      build build/<name>/<name>.cdi with pc/ as the disc root
# make assets    convert assets/ only
# make clean     remove build/<name>/      make assets-clean   remove pc/
#
# On Linux, the same code on a software PVR and a Dreamcast-sized heap:
# make host      build build/<name>/host/<name>
# make host-run  run it in a window
# make shot      render SHOT_FRAMES frames without a window -> build/<name>/shot.png
# make check     run each scene CHECK_FRAMES frames without a window: a line
#                each (finished? peak RAM? warnings?), no screenshots needed
# make edit      open the scene editor: on the scene last open, or SCENE=scenes/x.json
# make scene-shot  that scene drawn by the engine -> build/<name>/scene.png

# Only the Dreamcast build needs KOS; the Linux build and .glb conversion don't.
DMS_ROOT := $(abspath $(dir $(lastword $(MAKEFILE_LIST)))..)
NAME ?= $(notdir $(CURDIR))
SRCS ?= main.c
BAKE ?= 0
ENGINE ?= dc_engine dc_input dc_camera dc_model dc_player dc_draw2d dc_draw dc_debug dc_profile collision dc_scene
ENGINE += $(ENGINE_EXTRA)

# Converted assets go to pc/, read over dcload at /pc or from the disc at /cd.
PC  := pc
OUT := $(DMS_ROOT)/build/$(NAME)
ELF := $(OUT)/$(NAME).elf
CDI := $(OUT)/$(NAME).cdi

LIBS = -lsh4zam -lkosutils -lm -Wl,--gc-sections

.PHONY: all assets assets-clean clean run disc flycast testcast dist host host-run shot check
all: assets $(ELF)

# The engine is built once for every project (build/dms/); the project's own
# sources get its DEFINES and its folder on the include path
include $(DMS_ROOT)/mk/engine.mk
CFLAGS += $(DC_CFLAGS) -I$(CURDIR) $(DEFINES)
ENGINE_OBJS = $(addprefix $(ENGINE_DIR)/,$(addsuffix .o,$(ENGINE)))
OBJS        = $(addprefix $(OUT)/dc/,$(SRCS:.c=.o))

$(OUT)/dc/%.o: %.c $(TOOLCHAIN_STAMP)
	@mkdir -p $(@D)
	$(DC_CC) $(CFLAGS) -c $< -o $@

$(ELF): $(OBJS) $(ENGINE_OBJS)
	$(DC_CC) -o $@ $^ $(LIBS)

run: all
	$(KOS_LOADER) $(ELF) -m $(CURDIR)/$(PC)

# The same ELF as make run: assets under /pc/ are found on the disc at /cd/ (dms/dc_file.h)
disc: all
	mkdcdisc -e $(ELF) -D $(PC) -o $(CDI) -N

# The disc image in the Flycast emulator (FLYCAST=/path/to/flycast if it isn't on the PATH)
FLYCAST ?= flycast
flycast: disc
	$(FLYCAST) $(CDI)

# The ELF in testcast, a Flycast that takes -pc <folder> (TESTCAST=/path/to/it if elsewhere)
TESTCAST ?= $(DMS_ROOT)/testcast
testcast: all
	$(TESTCAST) $(ELF) -pc $(CURDIR)/$(PC)

dist: $(ELF)
	$(KOS_STRIP) $(ELF)

# The DC ELF, when KOS is here, tells the Linux build where the heap starts.
HOST_EXE = $(OUT)/host/$(NAME)
SHOT_FRAMES ?= 60
host: assets $(if $(KOS_BASE),$(ELF))
	$(MAKE) -C $(DMS_ROOT)/host PROJECT=$(CURDIR) NAME=$(NAME) SRCS="$(SRCS)" ENGINE="$(ENGINE)" DEFINES="$(DEFINES)"
host-run: host
	$(HOST_EXE)
shot: host
	$(HOST_EXE) --headless --frames $(SHOT_FRAMES) --shot $(OUT)/shot.png
CHECK_FRAMES ?= 300
check: host
	@$(DMS_ROOT)/tools/check.sh $(HOST_EXE) $(CURDIR) $(CHECK_FRAMES)

clean:
	-rm -rf $(OUT)
assets-clean:
	-rm -rf $(PC)

# --- Assets: assets/<dir>/<file> -> pc/<dir>/<file> ---------------------------
STRIPPY = $(DMS_ROOT)/tools/converter/strippy
DCACONV = $(DMS_ROOT)/tools/converter/dcaconv/dcaconv
PVRTEX  = $(KOS_BASE)/utils/pvrtex/pvrtex
STRIPPY_FLAGS = $(if $(filter 1,$(BAKE)),-bake,)
# Long, mono, looping, for streaming (PCM16: proven; ADPCM is 4x smaller).
MUSIC_FLAGS = -f PCM16 --long --loop

# GENERATED_GLBS: models a project's own rule creates under assets/.
# Models may be folders down (a brought-in map's props: assets/gmod/props_c17/)
GLBS  = $(sort $(shell find assets -name '*.glb' 2>/dev/null) $(GENERATED_GLBS))
PNGS  = $(wildcard assets/*/*.png)
AUDIO = $(wildcard assets/*/*.wav) $(wildcard assets/*/*.mp3)
BINS  = $(wildcard assets/*/*.bin)
# <name>.import.json beside a model holds its import settings (decimate,
# texture size and format): not a scene
IMPORTS = $(shell find assets -name '*.import.json' 2>/dev/null)
SCENES = $(filter-out $(IMPORTS),$(wildcard assets/*/*.json))

assets: $(patsubst assets/%.glb,$(PC)/%.dms,$(GLBS)) \
        $(patsubst assets/%.png,$(PC)/%.dt,$(PNGS)) \
        $(patsubst assets/%,$(PC)/%.dca,$(basename $(AUDIO))) \
        $(patsubst assets/%,$(PC)/%,$(BINS) $(SCENES))

$(STRIPPY):
	$(MAKE) -C $(DMS_ROOT)/tools/converter
$(DCACONV):
	$(MAKE) -C $(DMS_ROOT)/tools/converter/dcaconv

$(PC)/%.dms: assets/%.glb | $(STRIPPY)
	@mkdir -p $(@D)
	@echo "=== Converting $< $(if $(filter 1,$(BAKE)),(BAKED),) ==="
	cp $< $(@D)/
	cd $(@D) && $(STRIPPY) $(STRIPPY_FLAGS) $(call IMPORT_FLAG,$<) $(notdir $<) && rm -f $(notdir $<)

# A model with an import file is converted again when the file changes
IMPORT_FLAG = $(if $(wildcard $(1:.glb=.import.json)),-import $(abspath $(1:.glb=.import.json)))
$(foreach i,$(IMPORTS),$(eval $(i:assets/%.import.json=$(PC)/%.dms): $(i)))

$(PC)/%.dt: assets/%.png
	@mkdir -p $(@D)
	$(PVRTEX) -i $< -o $@ -f auto

# Sound effects fit one AICA channel (dcaconv resamples anything over 2^16 samples).
$(PC)/music/%.dca: assets/music/%.wav | $(DCACONV)
	@mkdir -p $(@D)
	$(DCACONV) -i $< -o $@ $(MUSIC_FLAGS)
$(PC)/music/%.dca: assets/music/%.mp3 | $(DCACONV)
	@mkdir -p $(@D)
	$(DCACONV) -i $< -o $@ $(MUSIC_FLAGS)
$(PC)/%.dca: assets/%.wav | $(DCACONV)
	@mkdir -p $(@D)
	$(DCACONV) -i $< -o $@
$(PC)/%.dca: assets/%.mp3 | $(DCACONV)
	@mkdir -p $(@D)
	$(DCACONV) -i $< -o $@

$(PC)/%.bin: assets/%.bin
	@mkdir -p $(@D)
	cp $< $@

# Scenes (dc_scene) are used as they are.
$(PC)/%.json: assets/%.json
	@mkdir -p $(@D)
	cp $< $@

-include $(OBJS:.o=.d)

# The scene editor on this project (tools/editor), and its scene drawn by the
# engine to a PNG without a window: make scene-shot SCENE=scenes/main.json
EDITOR = $(DMS_ROOT)/build/editor/dms-editor
SCENE ?=
.PHONY: edit scene-shot
$(EDITOR): FORCE
	$(MAKE) -C $(DMS_ROOT)/tools/editor
FORCE:
edit: assets $(EDITOR)
	$(EDITOR) $(CURDIR) $(if $(SCENE),--scene $(SCENE))
scene-shot: assets $(EDITOR)
	$(EDITOR) $(CURDIR) --scene $(or $(SCENE),scenes/main.json) --shot $(OUT)/scene.png
