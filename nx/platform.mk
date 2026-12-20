#############################################################################
# Return to Castle NX - Nintendo Switch platform settings
#
# Included by SP/Makefile after its own platform detection. Everything here
# is gated on PLATFORM=switch, so other platforms build exactly as upstream.
# Invoke through nx/Makefile, which passes the right PLATFORM/ARCH/USE_* set.
#############################################################################

ifeq ($(PLATFORM),switch)

ifeq ($(strip $(DEVKITPRO)),)
  $(error DEVKITPRO is not set. Install devkitPro (devkitA64 + libnx) first)
endif

NX_DIR      := $(abspath $(MOUNT_DIR)/../../nx)
PORTLIBS    := $(DEVKITPRO)/portlibs/switch
LIBNX       := $(DEVKITPRO)/libnx
NX_PREFIX   := $(DEVKITPRO)/devkitA64/bin/aarch64-none-elf-

CC          := $(NX_PREFIX)gcc
CXX         := $(NX_PREFIX)g++
RANLIB      := $(NX_PREFIX)gcc-ranlib
NX_LD       := $(NX_PREFIX)ld
NX_OBJCOPY  := $(NX_PREFIX)objcopy

NX_ARCH_FLAGS := -march=armv8-a+crc+crypto -mtune=cortex-a57 -mtp=soft -fPIE

# ARCH_STRING is escaped three times, like the upstream Linux block: the
# release target passes CFLAGS through one more shell.
# IOAPI_NO_64: newlib's off_t is already 64-bit, there is no fopen64.
# -fno-omit-frame-pointer: nx_crash.c walks the x29 chain for crash stacks.
NX_VERSION ?= $(shell git -C $(NX_DIR) describe --always --dirty 2>/dev/null || echo dev)

BASE_CFLAGS := $(NX_ARCH_FLAGS) -D__SWITCH__ -DNX_STATIC_MODULES \
  -fno-omit-frame-pointer -DNX_VERSION=\\\"$(NX_VERSION)\\\" \
  -DARCH_STRING=\\\"aarch64\\\" -DNO_VM_COMPILED -DIOAPI_NO_64 \
  -ffunction-sections -fno-strict-aliasing -Wall \
  -I$(NX_DIR)/code -I$(PORTLIBS)/include -I$(LIBNX)/include \
  -include $(NX_DIR)/code/nx_compat.h

OPTIMIZE    := -O2 -ffast-math
OPTIMIZEVM  := -O2

# Profile-guided optimisation (nx/Makefile PGO=gen / PGO=use, docs/BUILDING.md).
# gen: every object counts its paths into the gcov_info section; nx_pgo.c
# streams the counts to the card. use: each object reads the .gcda next to it,
# copied there from the merged profile by nx/Makefile.
ifeq ($(NX_PGO),gen)
  BASE_CFLAGS += -DPGO_GENERATE -fprofile-generate -fprofile-update=single \
    -fno-profile-values -fprofile-info-section=gcov_info
  NX_PGO_LDFLAGS := -fprofile-generate
endif
ifeq ($(NX_PGO),use)
  BASE_CFLAGS += -fprofile-use -fprofile-correction -fprofile-partial-training -fno-profile-values
endif

# Game modules are linked into the executable, not loaded with dlopen.
SHLIBEXT     := nx
SHLIBCFLAGS  := -fPIE
SHLIBLDFLAGS :=

SDL_CFLAGS  := -I$(PORTLIBS)/include/SDL2 -D_REENTRANT
# The renderers load every GL entry point through SDL_GL_GetProcAddress,
# so Mesa's desktop GL is reached through EGL without linking a libGL.
SDL_LIBS    := -lSDL2 -lEGL -lglapi -ldrm_nouveau
CLIENT_CFLAGS += $(SDL_CFLAGS)

CLIENT_LDFLAGS := -specs=$(LIBNX)/switch.specs $(NX_ARCH_FLAGS) $(NX_PGO_LDFLAGS) \
  -Wl,-Map,$(B)/$(CLIENTBIN).map -Wl,--gc-sections \
  -Wl,--wrap=Sys_ErrorDialog -Wl,--wrap=Com_QueueEvent \
  -Wl,--wrap=SV_Frame -Wl,--wrap=CL_Frame -Wl,--wrap=S_Update -Wl,--wrap=GLimp_EndFrame -Wl,--wrap=Cbuf_Execute \
  -Wl,--wrap=FS_ReadFile -Wl,--wrap=FS_Read \
  -Wl,--wrap=threadCreate -Wl,--wrap=threadClose \
  -Wl,--wrap=CL_CGameRendering -Wl,--wrap=RE_RenderScene -Wl,--wrap=RB_ExecuteRenderCommands \
  -Wl,--wrap=SV_SpawnServer -Wl,--wrap=CL_InitCGame -Wl,--wrap=SCR_UpdateScreen \
  -Wl,--wrap=fsFileRead -Wl,--wrap=fsFileWrite -Wl,--wrap=fsFileFlush -Wl,--wrap=fsFsOpenFile \
  -Wl,--wrap=fsFsCreateFile -Wl,--wrap=fsFsDeleteFile -Wl,--wrap=fsFsRenameFile \
  -Wl,--wrap=fsFsGetEntryType -Wl,--wrap=fsFsOpenDirectory \
  -Wl,--wrap=nouveau_bo_new -Wl,--wrap=nouveau_bo_ref -Wl,--wrap=nouveau_fence_unref_bo \
  -Wl,--wrap=nvc0_miptree_transfer_map -Wl,--wrap=nvc0_miptree_transfer_unmap -Wl,--wrap=GLimp_Shutdown \
  -Wl,--wrap=crc32 \
  -L$(PORTLIBS)/lib -L$(LIBNX)/lib

# NX_MODULE_OBJS is defined in nx/rules.mk; lazy expansion lets the client
# link line pick up the pre-linked qagame/cgame/ui objects.
CLIENT_LIBS   = $(NX_MODULE_OBJS) $(SDL_LIBS)
RENDERER_LIBS :=
THREAD_LIBS   :=
LIBS          := -lnx -lm

endif
