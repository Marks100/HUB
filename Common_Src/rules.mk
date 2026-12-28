# Shared by BM, FBL and APP: each image's Makefile includes this file (from its own folder), sets its variables, then includes image.mk.
# The test library (APP/test/build_system) includes it too, for COMMON_CFLAGS and APP_CFLAGS.
PROJECT_TYPE  := HUB
PROJECT_TITLE := HUB

MAKEFLAGS :=  --no-print-directory \
			  --no-builtin-rules \
			  --silent \

####################################################################################################
# OS Detection - TTLD is set by setup_paths.bat on Windows (C:\SVN_source\Tools)
# On Linux/CI, TTLD is not set so we fall back to system-installed tools
# All tools are expected to be on PATH (set by setup_paths.bat on Windows, installed on Linux)
####################################################################################################
ifdef TTLD
    OPEN_CMD    := start
else
    OPEN_CMD    := xdg-open
endif

GCOVR_EXE  := gcovr

# ARM toolchain
ARM		    := arm-none-eabi
CC		    := $(ARM)-gcc
LD		    := $(ARM)-gcc
OBJCOPY	    := $(ARM)-objcopy
AS          := $(ARM)-as
AR          := $(ARM)-ar
NM          := $(ARM)-nm
STRIP       := $(ARM)-strip

# MinGW toolchain (for test environment)
MINGW       := i686-w64-mingw32
MINGW_CC    := $(MINGW)-gcc
MINGW_AR    := $(MINGW)-ar
MINGW_LD    := $(MINGW)-gcc

# Common tools
SREC        := srec_cat
ZIP         := 7za

# The STM32F103C8 is a Cortex-M3
CPU_FLAGS   := -mcpu=cortex-m3 -mthumb

LDFLAGS_COMMON := \
	$(CPU_FLAGS) \
	-g \
	-nostartfiles \
	-Wl,--gc-sections \

# Shared by the firmware and the x86 test library (APP/test/build_system), so both compile the code the same way.
# Nothing that changes a struct layout or needs the ARM compiler belongs here.
COMMON_CFLAGS := \
	-Wall \
	-Wno-unknown-pragmas \
	-Wno-main \
	-trigraphs \
	-Wno-pragmas \
	-Wno-pointer-sign \
	-ffunction-sections \
	-fdata-sections \
	-Wno-format \
	-Wno-unused-function \
	-Wno-unused-variable \
	-Wno-unused-but-set-variable \
	-Wswitch-default \
	-DSTM32F103xB \
	-DTARGET_STM32F103C8T6 \
	-DTARGET_STM32F1 \
	-DSTM32F10X_MD \
	-DGPIO_HW_NO_EXTI_HANDLERS \

# Firmware only: the Cortex-M3 target, its packed layout and its debug format
CFLAGS :=  \
	$(COMMON_CFLAGS) \
	-mcpu=cortex-m3 \
	-mthumb \
	-fshort-enums \
	-fpack-struct=1 \
	-fstack-usage \
	-g3 \
	-gdwarf-4 \
	-c \
	-Wl,--print-memory-usage \
	-MMD \
	-MP \
	-D__ASSEMBLY__ \


# GCC 15 turns a bit by bit CRC loop into a lookup table: several KB of flash, too much for the boot images.
# Older compilers do not know the option.
ifneq ($(filter 15.% 16.%,$(shell $(CC) -dumpversion)),)
    CFLAGS += -fno-optimize-crc
endif
# APP only, shared with the x86 test library: FAULT_MGR slot cap. APP defines no faults yet (no fault table, no
# monitors), so the module's default of 64 slots only costs RAM. 8 is a placeholder - raise it when APP gets a real
# fault table; init rejects a table larger than this, so it cannot silently overflow.
# CANTP: APP is classic CAN only, so the frames it queues need 8 bytes, not the 64 of CAN FD (56 bytes less for each of the 10 queued frames of the
# two instances), and the two instances between them use 2 transport ID pairs, not 10. A table with more pairs does not compile; an FD configuration is refused.
APP_CFLAGS := -DFAULT_MGR_MAX_FAULTS=8 -DCANTP_MAX_FRAME_SIZE=8u -DCANTP_MAX_NUM_TP_IDS=2u

#either s32k or stm32 currently supported
CPU_TYPE                 := stm32f103

# Hardware variant, SUPER_PILL or BLUE_PILL (Common_Src/PROJ_CONFIG/HAL_config.h): the APP's alone. APP/Makefile gives the APP its own Build/<VARIANT> and
# passes -DHW_VARIANT, so one variant never links with another's objects. BM and FBL are the same for every board (their outputs are byte for byte
# the same for both), so they always build once into their own Build/, with no variant: no BM or FBL code may depend on it.
HW_VARIANT               ?= SUPER_PILL
BUILD_OUT_DIR            := Build

BUILD_ENV_BIN            := ../BuildEnv/xBuildEnv/bin
COMMON_MODULES_DIR       := ../xCOMMON_MODULES/Src
MCAL_DIR                 := $(COMMON_MODULES_DIR)/MCAL/stm32/stm32f10x
MCAL_CMSIS_DIR           := $(COMMON_MODULES_DIR)/MCAL/stm32/cmsis_core
COMMON_SRC_DIRS          := ../Common_Src ../xCOMMON_MODULES/Src ../xCOMMON_MODULES/cfg

# The vendor MCAL is built with these on top of CFLAGS. None today: the warnings above are already the lenient ones
MCAL_WARNINGS            :=
RELEASE_PACKAGE_BASE_DIR := ../Release_package

# Build timing - captured at Makefile parse time so all targets share one start point
START_TIME               := $(shell date +%s)

# Parallel job count - set explicitly or leave unset to auto-detect via nproc
#JOBS                     := 1
JOBS                      ?= $(shell nproc 2>/dev/null || echo 6)
