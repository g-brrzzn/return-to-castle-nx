#############################################################################
# Return to Castle NX - top-level Switch build
#
#   make -C nx            build release/return-to-castle-nx.nro
#   make -C nx modules    build only the three game modules (no SDL needed)
#   make -C nx clean
#
# Needs devkitPro with devkitA64, libnx and the switch-sdl2 / switch-mesa
# portlibs (see docs/BUILDING.md).
#############################################################################

ifeq ($(strip $(DEVKITPRO)),)
  $(error DEVKITPRO is not set. Install devkitPro (devkitA64 + libnx) first)
endif

APP_TITLE   := Return to Castle NX
APP_AUTHOR  := Return to Castle NX contributors
APP_VERSION := 1.1.0

NX_ROOT     := $(abspath $(dir $(lastword $(MAKEFILE_LIST))))
SP_DIR      := $(NX_ROOT)/../SP
OUT_DIR     := $(NX_ROOT)/../release
TARGET      := return-to-castle-nx

BUILD_DIR   := build-nx
ELF         := $(SP_DIR)/$(BUILD_DIR)/release-switch-aarch64/iowolfsp.elf
TOOLS       := $(DEVKITPRO)/tools/bin
ICON        := $(NX_ROOT)/assets/icon.jpg

# Everything the Switch cannot do (dlopen, cURL, Mumble, VoIP) is off.
# OpenAL is off for now: sound goes through SDL audio until an OpenAL Soft
# portlib is wired in.
SP_FLAGS := PLATFORM=switch ARCH=aarch64 FILE_ARCH=aarch64 \
	COMPILE_PLATFORM=$(shell uname -s | tr A-Z a-z) \
	BUILD_DIR=$(BUILD_DIR) FULLBINEXT=.elf \
	BUILD_SERVER=0 BUILD_GAME_SO=0 BUILD_GAME_QVM=0 BUILD_RENDERER_REND2=0 \
	USE_RENDERER_DLOPEN=0 USE_OPENAL=0 USE_OPENAL_DLOPEN=0 \
	USE_CURL=0 USE_CURL_DLOPEN=0 USE_MUMBLE=0 USE_VOIP=0 \
	USE_FREETYPE=0 USE_INTERNAL_LIBS=1 USE_LOCAL_HEADERS=0 \
	USE_GIT=

ifneq ($(wildcard $(ICON)),)
  NRO_ICON := --icon=$(ICON)
endif

.PHONY: all modules elf clean

all: $(OUT_DIR)/$(TARGET).nro

modules:
	$(MAKE) -C $(SP_DIR) $(SP_FLAGS) nx-modules

elf:
	$(MAKE) -C $(SP_DIR) $(SP_FLAGS) release

$(OUT_DIR)/$(TARGET).nro: elf
	@mkdir -p $(OUT_DIR)
	$(TOOLS)/nacptool --create "$(APP_TITLE)" "$(APP_AUTHOR)" "$(APP_VERSION)" $(OUT_DIR)/$(TARGET).nacp
	$(TOOLS)/elf2nro $(ELF) $@ --nacp=$(OUT_DIR)/$(TARGET).nacp $(NRO_ICON)
	@# Keep the ELF of every build: crash offsets in logs are read against it
	@# (aarch64-none-elf-addr2line -f -C -i -e release/return-to-castle-nx.elf 0x...).
	cp $(ELF) $(OUT_DIR)/$(TARGET).elf
	@echo "Built $@"

clean:
	# the build's own files only: release/ also keeps each version and console kit
	rm -rf $(SP_DIR)/$(BUILD_DIR) $(addprefix $(OUT_DIR)/$(TARGET).,nro elf nacp)
