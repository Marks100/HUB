####################################################################################################
#                              FBL - Field Bootloader Build System (STM32F103C8)                   #
####################################################################################################
# What the FBL is built from. How an image is built (compile, link, hex, CRC, signing, memory report, clean) is ../Common_Src/image.mk, the same for
# BM, FBL and APP.
include ../Common_Src/rules.mk

# The same for every board: built once into Build/ (rules.mk), whatever HW_VARIANT says, which they are not given
IMAGE_BOARD         := every board

.DEFAULT_GOAL := fbl_build

IMAGE               := FBL
IMAGE_LINKER_SCRIPT := linker_script/STM32F103C8_FBL_flash.ld
IMAGE_PRE_COMPILE   := autoversion
AUTOVERSION_FILE    := Src/autoversion.h
IMAGE_CLEAN_EXTRA   := $(AUTOVERSION_FILE)
IMAGE_PIE_SKIP      := Shared

# BM validates the FBL the way it validates the APP: the xCOMMON HEADER.h header at the start of its region, with the CRC of [code start, code end]
# and a signature over it. The addresses are memory_map.ld's, read from the ELF by image.mk. FBL_CODE_END in particular must exactly match BM's
# __fbl_code_end__ (the same symbol): that is the range app_crc_injector and app_signer sign, so a mismatch makes a legitimately signed FBL fail BM's validation.
IMAGE_HEADER        := fbl

# Signing key - must stay in lockstep with APP/Makefile (the same two values) and with whatever BM verifies with (HMAC-SHA256, the same secret for both stages).
IMAGE_SIGN_ALGORITHM := hmac-sha256
IMAGE_SIGN_KEY       := ../Tool_cfg/SigningKeys/hmac_secret.txt

# Always -Os: the 24 KB partition is tight (-Og is ~2.9 KB bigger). To step through the FBL, build with `make FBL_OPTIMISATION=-Og`: the flags are kept in
# Build/<variant>/build_flags.txt, so a change of them rebuilds everything. The MCAL stays -Os either way: vendored code we never step through.
FBL_OPTIMISATION    ?= -Os
IMAGE_OPTIMISATION  := $(FBL_OPTIMISATION)

####################################################################################################
# Sources
####################################################################################################
# Curated list, not a glob over CAN_TRCV/CANTP/UDS/etc.: every file below is one the FBL actually calls (the source project's FBL globbed its
# whole MCAL tree and pulled in ~47 KB of unused NXP SDK drivers).
IMAGE_C_SRCS := \
    Src/fbl_main.c \
    Src/INT_STUBS/INTEGRATION_STUBS.c \
    Src/UDS_CFG/UDS_config.c \
    $(COMMON_MODULES_DIR)/FBL/FBL.c \
    ../Common_Src/FBL_NVM_BLOCKS/FBL_NVM_BLOCKS.c \
    ../Common_Src/FBL_NVM_BLOCKS/FBL_NVM_BLOCKS_MIGRATE.c \
    $(COMMON_MODULES_DIR)/VPM/VPM_COMMON.c \
    $(COMMON_MODULES_DIR)/VPM/VPM_SERVER.c \
    ../Common_Src/VPM_CFG/VPM_config.c \
    $(COMMON_MODULES_DIR)/HEADER/HEADER.c \
    $(COMMON_MODULES_DIR)/UDS/UDS.c \
    $(COMMON_MODULES_DIR)/CANTP/CANTP.c \
    $(COMMON_MODULES_DIR)/FIFO/FIFO.c \
    $(COMMON_MODULES_DIR)/PDUR/PDUR.c \
    $(COMMON_MODULES_DIR)/CANIF/CANIF.c \
    $(COMMON_MODULES_DIR)/CAN_TRCV/TJA1051/TJA1051.c \
    $(COMMON_MODULES_DIR)/SHARED_RAM/SHARED_RAM.c \
    ../Common_Src/BOOT_HANDOFF/BOOT_HANDOFF.c \
    ../Common_Src/DATASET_CFG/DATASET_config.c \
    $(COMMON_MODULES_DIR)/MCU_JUMP_CORTEXM/MCU_JUMP_CORTEXM.c \
    $(COMMON_MODULES_DIR)/CHKSUM/CHKSUM.c \
    $(COMMON_MODULES_DIR)/CHKSUM/crc_hw_driver.c \
    $(COMMON_MODULES_DIR)/CHKSUM/CRC_HW_STM32F103.c \
    $(COMMON_MODULES_DIR)/CLKS/CLK_STM32F1.c \
    $(COMMON_MODULES_DIR)/FLS/FLS_STM32F1.c \
    $(COMMON_MODULES_DIR)/NVM_GEN2/NVM_GEN2.c \
    $(COMMON_MODULES_DIR)/SYSTICK/SYSTICK.c \
    $(COMMON_MODULES_DIR)/TIME_MGR/TIME_MGR.c \
    $(COMMON_MODULES_DIR)/CALENDAR/CALENDAR.c \
    $(COMMON_MODULES_DIR)/VER/VER.c \
    $(COMMON_MODULES_DIR)/STDC/STDC.c \
    $(COMMON_MODULES_DIR)/SELMATH/SELMATH.c \
    ../Common_Src/HAL_CAN/HAL_CAN.c \
    ../Common_Src/HAL_I2C/HAL_I2C.c \
    $(COMMON_MODULES_DIR)/SH1106/SH1106.c \
    $(COMMON_MODULES_DIR)/SH1106/SH1106_fonts.c

# Vendored ST StdPeriph sources: startup_stm32f10x_md.c is used exactly as BM and APP use it. FBL genuinely relies on SysTick and CAN RX
# interrupts, which a hand-rolled vector table (what the FBL once had) has no defined vectors for at all.
IMAGE_MCAL_C_SRCS := \
    $(MCAL_DIR)/core/startup/startup_stm32f10x_md.c \
    $(MCAL_DIR)/src/stm32f10x_rcc.c \
    $(MCAL_DIR)/src/stm32f10x_flash.c \
    $(MCAL_DIR)/src/stm32f10x_crc.c \
    $(MCAL_DIR)/src/stm32f10x_can.c \
    $(MCAL_DIR)/src/stm32f10x_gpio.c \
    $(MCAL_DIR)/src/stm32f10x_i2c.c \
    $(MCAL_DIR)/src/misc.c \
    $(MCAL_DIR)/core/system_stm32f10x.c

IMAGE_INCLUDES := \
    -I Src \
    -I Src/INT_STUBS \
    -I Src/UDS_CFG \
    -I $(COMMON_MODULES_DIR)/FBL \
    -I $(COMMON_MODULES_DIR)/UDS \
    -I $(COMMON_MODULES_DIR)/COMSTACK \
    -I $(COMMON_MODULES_DIR)/CANTP \
    -I $(COMMON_MODULES_DIR)/FIFO \
    -I $(COMMON_MODULES_DIR)/PDUR \
    -I $(COMMON_MODULES_DIR)/CAN_TRCV/TJA1051 \
    -I $(COMMON_MODULES_DIR)/CANIF \
    -I $(COMMON_MODULES_DIR)/SHARED_RAM \
    -I $(COMMON_MODULES_DIR)/HEADER \
    -I $(COMMON_MODULES_DIR)/MCU_JUMP_CORTEXM \
    -I $(COMMON_MODULES_DIR)/CHKSUM \
    -I $(COMMON_MODULES_DIR)/CLKS \
    -I $(COMMON_MODULES_DIR)/FLS \
    -I $(COMMON_MODULES_DIR)/NVM_GEN2 \
    -I $(COMMON_MODULES_DIR)/SYSTICK \
    -I $(COMMON_MODULES_DIR)/TIME_MGR \
    -I $(COMMON_MODULES_DIR)/CALENDAR \
    -I $(COMMON_MODULES_DIR)/VER \
    -I $(COMMON_MODULES_DIR)/STDC \
    -I $(COMMON_MODULES_DIR)/SELMATH \
    -I $(COMMON_MODULES_DIR)/stdio \
    -I $(COMMON_MODULES_DIR)/SH1106 \
    -I $(COMMON_MODULES_DIR)/GFX \
    -I $(COMMON_MODULES_DIR)/DBG_MGR \
    -I $(COMMON_MODULES_DIR) \
    -I ../Common_Src/HAL_CAN \
    -I ../Common_Src/HAL_I2C \
    -I ../Common_Src/PROJ_CONFIG \
    -I ../Common_Src/FBL_NVM_BLOCKS \
    -I $(COMMON_MODULES_DIR)/VPM \
    -I ../Common_Src/VPM_CFG \
    -I ../Common_Src/BOOT_HANDOFF \
    -I ../Common_Src/DATASET_CFG

include ../Common_Src/image.mk

####################################################################################################
# Targets
####################################################################################################
.PHONY: fbl_build fbl_clean fbl_rebuild autoversion

fbl_build: image_build

fbl_rebuild: image_rebuild

fbl_clean: image_clean

# Generates Src/autoversion.h from project.yml (major.minor.patch + current git SHA), the same sVersion pattern as APP/Makefile's autoversion target.
# Must run before any source that includes VER.h (see xCOMMON_MODULES/Src/VER/VER.h) is compiled.
autoversion:
	@$(BUILD_ENV_BIN)/sVersion -a Src --yml project.yml && echo "--> Generating autoversion header file..."
