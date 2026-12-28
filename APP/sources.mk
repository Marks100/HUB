####################################################################################################
#  sources.mk - what the APP is built from
####################################################################################################
# The APP's own sources (Src), then Common_Src's and xCOMMON_MODULES' (every module, whatever the APP calls: the linker drops what it does not
# use). That order is the link order. The xCOMMON cfg folder, the CRYPTO tree (BM's and the test library's own), the tests and the FreeRTOS tree
# (which the APP does not use) are left out. The MCAL is the medium-density STM32F103C8T6's: the low- and high-density startup files are not built.
APP_SRC_DIRS     := Src
APP_C_SRCS       := $(shell find $(APP_SRC_DIRS) -type f -name '*.c')
COMMON_C_SRCS    := $(shell find $(COMMON_SRC_DIRS) -type f -name '*.c' ! -path '*/test/*' ! -path '*/MCAL/*' ! -path '*/CRYPTO/*' ! -path '*/xCOMMON_MODULES/cfg/*' ! -path '*/FREERTOS/*' ! -name 'CRC_HW_*.c')
# the CRC unit driver of this MCU only: the others in that folder are for other MCUs
COMMON_C_SRCS    += ../xCOMMON_MODULES/Src/CHKSUM/CRC_HW_STM32F103.c
APP_FW_SRCS      := $(APP_C_SRCS) $(COMMON_C_SRCS)
APP_MCAL_SRCS    := $(shell find $(MCAL_DIR) -type f -name '*.c' ! -name 'startup_stm32f10x_ld.c' ! -name 'startup_stm32f10x_hd.c')

# Include paths: every folder of the APP and of the common sources. The MCAL's are added by image.mk
APP_INCLUDES     := $(addprefix -I ,$(shell find $(APP_SRC_DIRS) $(COMMON_SRC_DIRS) -type d ! -path '*/MCAL/*' ! -path '*/FREERTOS/*' ! -path '*/CRYPTO/*'))
