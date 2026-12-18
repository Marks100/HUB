####################################################################################################
#                              BM - Boot Manager Build System (STM32F103C8)                        #
####################################################################################################
# What BM is built from. How an image is built (compile, link, hex, memory report, clean) is ../Common_Src/image.mk, the same for BM, FBL and APP.
include ../Common_Src/rules.mk

# The same for every board: built once into Build/ (rules.mk), whatever HW_VARIANT says, which they are not given
IMAGE_BOARD         := every board

.DEFAULT_GOAL := bm_build

IMAGE               := BM
IMAGE_LINKER_SCRIPT := linker_script/STM32F103C8_BM_flash.ld
IMAGE_PIE_SKIP      := Shared

# RELEASE=y builds the size-optimised image, a plain make is debuggable (-Og keeps variables live and control flow in source order, which -Os destroys).
ifeq ($(RELEASE),y)
    IMAGE_OPTIMISATION := -Os
else
    IMAGE_OPTIMISATION := -Og
endif

# Secure boot HMAC secret - both files gitignored (see .gitignore). HMAC_SECRET_FILE is the one thing that needs provisioning out-of-band
# (openssl rand -hex 32); HMAC_SECRET_HEADER is generated from it below, never hand-edited, never committed, and can't drift from what
# app_signer actually signs with.
HMAC_SECRET_FILE    := ../Tool_cfg/SigningKeys/hmac_secret.txt
HMAC_SECRET_HEADER  := Src/secure_boot_hmac_secret.h

####################################################################################################
# Sources
####################################################################################################
# Which crypto backends BM compiles, and with what flags, follows from Src/CRYPTO_config.h - edit that file, not these lists
# (see xCOMMON_MODULES/Src/CRYPTO/makefile.mk)
include $(COMMON_MODULES_DIR)/CRYPTO/makefile.mk
CRYPTO_CONFIG   := Src/CRYPTO_config.h
CRYPTO_C_SRCS   := $(call crypto_srcs,$(CRYPTO_CONFIG))
CRYPTO_INCLUDES := $(call crypto_includes,$(CRYPTO_CONFIG))
CRYPTO_DEFINES  := $(call crypto_defines,$(CRYPTO_CONFIG))

# Curated list: only what the boot decision needs. The boot decision itself is xCOMMON's BM module.
IMAGE_C_SRCS := \
    Src/bm_main.c \
    $(COMMON_MODULES_DIR)/BM/BM.c \
    $(COMMON_MODULES_DIR)/SHARED_RAM/SHARED_RAM.c \
    ../Common_Src/BOOT_HANDOFF/BOOT_HANDOFF.c \
    ../Common_Src/DATASET_CFG/DATASET_config.c \
    $(COMMON_MODULES_DIR)/MCU_JUMP_CORTEXM/MCU_JUMP_CORTEXM.c \
    $(COMMON_MODULES_DIR)/CHKSUM/CHKSUM.c \
    $(COMMON_MODULES_DIR)/CHKSUM/crc_hw_driver.c \
    $(COMMON_MODULES_DIR)/CHKSUM/CRC_HW_STM32F103.c \
    $(COMMON_MODULES_DIR)/CLKS/CLK_STM32F1.c \
    $(COMMON_MODULES_DIR)/STDC/STDC.c \
    $(CRYPTO_C_SRCS)

# Vendored ST StdPeriph sources: startup_stm32f10x_md.c is used exactly as FBL and APP use it, unmodified, providing the real vector table,
# Reset_Handler (.data/.bss init), SystemInit() and the call into main() (bm_main.c's void main(void)): one startup flow for all three images.
# Always built at -Os (see image.mk): code we never touch.
IMAGE_MCAL_C_SRCS := \
    $(MCAL_DIR)/core/startup/startup_stm32f10x_md.c \
    $(MCAL_DIR)/src/stm32f10x_rcc.c \
    $(MCAL_DIR)/src/stm32f10x_flash.c \
    $(MCAL_DIR)/src/stm32f10x_crc.c \
    $(MCAL_DIR)/core/system_stm32f10x.c

IMAGE_INCLUDES := \
    -I Src \
    -I $(COMMON_MODULES_DIR)/BM \
    -I $(COMMON_MODULES_DIR)/SHARED_RAM \
    -I $(COMMON_MODULES_DIR)/HEADER \
    -I $(COMMON_MODULES_DIR)/MCU_JUMP_CORTEXM \
    -I $(COMMON_MODULES_DIR)/CHKSUM \
    -I $(COMMON_MODULES_DIR)/CLKS \
    $(CRYPTO_INCLUDES) \
    -I $(COMMON_MODULES_DIR)/STDC \
    -I $(COMMON_MODULES_DIR)/SELMATH \
    -I $(COMMON_MODULES_DIR)/stdio \
    -I $(COMMON_MODULES_DIR) \
    -I ../Common_Src/PROJ_CONFIG \
    -I ../Common_Src/BOOT_HANDOFF \
    -I ../Common_Src/DATASET_CFG

IMAGE_DEFINES     := $(CRYPTO_DEFINES)
IMAGE_PRE_COMPILE := gen_hmac_secret_header

include ../Common_Src/image.mk

####################################################################################################
# Targets
####################################################################################################
.PHONY: bm_build bm_clean bm_rebuild gen_hmac_secret_header

bm_build: image_build

bm_rebuild: image_rebuild

bm_clean: image_clean

# HMAC_SECRET_FILE gets its own rule so a missing secret still fails with a clear "run this openssl command" message instead of Make's
# generic "No rule to make target ... Stop".
$(HMAC_SECRET_FILE):
	@echo "ERROR: secret file not found: $(HMAC_SECRET_FILE)" >&2
	@echo "       Generate one with: openssl rand -hex 32 > $(HMAC_SECRET_FILE)" >&2
	@exit 1

# A real prerequisite: the header is only regenerated (and bm_main.o only recompiled) when hmac_secret.txt changes or the header does not exist yet
$(HMAC_SECRET_HEADER): $(HMAC_SECRET_FILE)
	@$(BUILD_ENV_BIN)/gen_secure_boot_hmac_header $(HMAC_SECRET_FILE) --output=$(HMAC_SECRET_HEADER)

gen_hmac_secret_header: $(HMAC_SECRET_HEADER)
