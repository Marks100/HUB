####################################################################################################
#  image.mk - how an STM32F103 image is built: included by BM/Makefile, FBL/Makefile and APP/Makefile
#
#  The image's Makefile includes ../Common_Src/rules.mk, sets the variables below, then includes this file, and adds only what is its own
#  (its target names, autoversion, the APP's variants, datasets, full image, flash pack, tests and release package).
#
#    IMAGE                 BM, FBL or APP: the name of the outputs (<BUILD_OUT_DIR>/<IMAGE>.elf, .hex, .bin, .map)
#    IMAGE_C_SRCS          the image's own C sources (the project's, Common_Src's and xCOMMON_MODULES')
#    IMAGE_MCAL_C_SRCS     the vendored ST StdPeriph sources it uses. Their folders are its MCAL header path
#    IMAGE_INCLUDES        -I options for its own sources (the MCAL's are added here, as -isystem)
#    IMAGE_OPTIMISATION    -Os or -Og for its own sources (the MCAL is always -Os)
#    IMAGE_LINKER_SCRIPT   its linker script, which INCLUDEs Common_Src/MEMORY_MAP/memory_map.ld
#  Optional:
#    IMAGE_DEFINES         -D options for its own sources only
#    IMAGE_HEADER          fbl or app: the image starts with the xCOMMON HEADER.h header BM checks. The hex is then padded to the whole
#                          region and the CRC put in its header; the addresses are the ELF's __<IMAGE_HEADER>_header_start__,
#                          _code_start__ and _code_end__ symbols (memory_map.ld), so no address is written here
#    IMAGE_SIGN_KEY        with IMAGE_HEADER: the key the CRC hex is signed with (app_signer), into <IMAGE>_signed.hex, which is then the
#    IMAGE_SIGN_ALGORITHM  image to flash. The algorithm must be the one BM verifies with
#    IMAGE_PRE_COMPILE     targets made before any of its sources is compiled (the autoversion header, BM's secret header)
#    IMAGE_BOARD           what its banner says it is built for (the APP's HW_VARIANT by default; BM and FBL: every board)
#    IMAGE_PIE_SKIP        regions left out of its memory pie chart
#    IMAGE_CLEAN_EXTRA     files its clean deletes besides its BUILD_OUT_DIR
#
#  Targets: image_build, image_clean, image_rebuild, memory_stats, memory_pie_chart, object_stats
#  A change of compiler or linker flags (RELEASE=y, HW_VARIANT=..., FBL_OPTIMISATION=...) rebuilds everything: they are kept in
#  <BUILD_OUT_DIR>/build_flags.txt, which every object depends on.
####################################################################################################
.SUFFIXES: .c .o .d
SHELL       := /bin/bash
.SHELLFLAGS := -ec -o pipefail

# Common_Src/MEMORY_MAP: one level up from the image's folder
MEMORY_MAP_DIR := ../Common_Src/MEMORY_MAP
MEMORY_MAP_LD  := $(MEMORY_MAP_DIR)/memory_map.ld

IMAGE_BOARD ?= $(HW_VARIANT)

OBJ_DIR      := $(BUILD_OUT_DIR)/obj
MCAL_OBJ_DIR := $(OBJ_DIR)/mcal

IMAGE_ELF        := $(BUILD_OUT_DIR)/$(IMAGE).elf
IMAGE_MAP        := $(BUILD_OUT_DIR)/$(IMAGE).map
IMAGE_HEX        := $(BUILD_OUT_DIR)/$(IMAGE).hex
IMAGE_BIN        := $(BUILD_OUT_DIR)/$(IMAGE).bin
IMAGE_CRC_HEX    := $(BUILD_OUT_DIR)/$(IMAGE)_with_CRC.hex
IMAGE_SIGNED_HEX := $(BUILD_OUT_DIR)/$(IMAGE)_signed.hex
# The STM32 CRC unit's CRC-32 (xCOMMON CRC_HW_STM32F103.c), the one BM's hardware CRC computes. Not plain crc32: the F1's unit cannot reflect or complement
IMAGE_CRC_TYPE   := stm32-hw-crc32
# The hex a programmer flashes: the signed one, else the one with the CRC for an image with a header, else the plain one
IMAGE_OUT_HEX    := $(if $(IMAGE_HEADER),$(if $(IMAGE_SIGN_KEY),$(IMAGE_SIGNED_HEX),$(IMAGE_CRC_HEX)),$(IMAGE_HEX))

COMPILER_OUTPUT  := $(BUILD_OUT_DIR)/compiler_warnings.txt
MEM_OUTPUT_FILE  := $(BUILD_OUT_DIR)/memory_analysis.txt
MEM_CSV_FILE     := $(BUILD_OUT_DIR)/memory_analysis.csv
MEM_PIE_FILE     := $(BUILD_OUT_DIR)/memory_analysis_pie_chart.html
OBJECT_SIZE_FILE := $(BUILD_OUT_DIR)/object_sizes.txt
# The objects to link, in a response file: all of them on the command line is close to the length the shell here allows
LINK_OBJECT_LIST := $(BUILD_OUT_DIR)/link_objects.rsp
# The linker script with memory_map.ld in place of its INCLUDE: memory_analyser_stm32 reads the regions from one file
MEM_LINKER_SCRIPT := $(BUILD_OUT_DIR)/$(IMAGE)_memory.ld

####################################################################################################
# Sources and objects
####################################################################################################
# The words of a list, each once, in the order they first appear
uniq = $(if $1,$(firstword $1) $(call uniq,$(filter-out $(firstword $1),$1)))

# Objects are named after their source's file name alone (VPATH finds the source)
IMAGE_ALL_SRCS  := $(IMAGE_C_SRCS) $(IMAGE_MCAL_C_SRCS)

IMAGE_C_OBJS    := $(patsubst %.c,$(OBJ_DIR)/%.o,$(notdir $(IMAGE_C_SRCS)))
IMAGE_MCAL_OBJS := $(patsubst %.c,$(MCAL_OBJ_DIR)/%.o,$(notdir $(IMAGE_MCAL_C_SRCS)))
# The link order: the image's own objects, then the MCAL's
IMAGE_OBJS      := $(IMAGE_C_OBJS) $(IMAGE_MCAL_OBJS)
VPATH           := $(sort $(dir $(IMAGE_ALL_SRCS)))

# The vendor MCAL's header folders: CMSIS, the StdPeriph's own, then the folder of every MCAL source used. Given as system headers, so
# they raise no warnings (see MCAL_WARNINGS in rules.mk)
MCAL_INC_DIRS := $(call uniq,$(COMMON_MODULES_DIR)/MCAL $(MCAL_CMSIS_DIR) $(MCAL_DIR)/core $(MCAL_DIR)/inc \
                             $(patsubst %/,%,$(dir $(IMAGE_MCAL_C_SRCS))))
INCLUDES      := $(IMAGE_INCLUDES) -I $(MEMORY_MAP_DIR) $(addprefix -isystem ,$(MCAL_INC_DIRS))

####################################################################################################
# Flags
####################################################################################################
# Vendored ST StdPeriph code we never touch: always size-optimised, whatever IMAGE_OPTIMISATION is
MCAL_OPTIMISATION := -Os

LDFLAGS := \
    $(LDFLAGS_COMMON) \
    $(IMAGE_OPTIMISATION) \
    --specs=nano.specs \
    --specs=nosys.specs \
    "-Wl,-Map=$(IMAGE_MAP)" \
    -L$(dir $(IMAGE_LINKER_SCRIPT)) \
    -L$(MEMORY_MAP_DIR) \
    -T$(IMAGE_LINKER_SCRIPT) \
    -o $(IMAGE_ELF)

# Everything a compile or the link is given. When it differs from the last build's, the file is rewritten, and its new time rebuilds
# every object: a flag change is never half applied. When it is the same, the file is left alone and nothing is rebuilt. The flags are
# written by make's $(file) (not echoed through the shell): with one -I per module they are too long for a shell command line.
IMAGE_FLAGS_FILE := $(BUILD_OUT_DIR)/build_flags.txt
IMAGE_FLAGS      := $(strip $(CC) $(CFLAGS) $(IMAGE_OPTIMISATION) $(IMAGE_DEFINES) $(MCAL_WARNINGS) $(MCAL_OPTIMISATION) $(INCLUDES) $(LDFLAGS))

.PHONY: FORCE
$(IMAGE_FLAGS_FILE): FORCE
	@mkdir -p $(@D)
	$(file >$@.new,$(IMAGE_FLAGS))
	@if cmp -s $@.new $@ 2>/dev/null; then rm -f $@.new; else mv -f $@.new $@; fi

####################################################################################################
# Rules
####################################################################################################
.PHONY: image_build image_clean image_rebuild memory_stats memory_pie_chart object_stats

# The image and its memory report, its sources compiled $(JOBS) at a time. The compiler's messages are kept in compiler_warnings.txt too.
image_build:
	@echo ""
	@echo "======================================================================"
	@echo "                    Building $(IMAGE) for $(IMAGE_BOARD), $(JOBS) cores "
	@echo "======================================================================"
	@echo ""
	@mkdir -p $(BUILD_OUT_DIR)
	@echo Compiler warnings generated by $(CC) for $(IMAGE) > $(COMPILER_OUTPUT)
	@$(MAKE) --no-print-directory -j$(JOBS) memory_stats

# One after the other, whatever -j says: a clean that ran beside the build would delete what it makes
image_rebuild:
	@$(MAKE) --no-print-directory image_clean
	@$(MAKE) --no-print-directory image_build

image_clean:
	@rm -fr $(BUILD_OUT_DIR) $(IMAGE_CLEAN_EXTRA)
	@echo "--> $(IMAGE) cleaned"

$(OBJ_DIR) $(MCAL_OBJ_DIR):
	@mkdir -p $@

$(OBJ_DIR)/%.o: %.c $(IMAGE_FLAGS_FILE) | $(OBJ_DIR) $(IMAGE_PRE_COMPILE)
	@echo "--> Compiling $(notdir $@)..."
	@$(CC) $(CFLAGS) $(IMAGE_OPTIMISATION) $(INCLUDES) $(IMAGE_DEFINES) -c $< -o $@ 2>&1 | tee -a $(COMPILER_OUTPUT) >&2

$(MCAL_OBJ_DIR)/%.o: %.c $(IMAGE_FLAGS_FILE) | $(MCAL_OBJ_DIR)
	@echo "--> Compiling $(notdir $@)..."
	@$(CC) $(CFLAGS) $(MCAL_WARNINGS) $(MCAL_OPTIMISATION) $(INCLUDES) -c $< -o $@ 2>&1 | tee -a $(COMPILER_OUTPUT) >&2

# The value of a linker symbol of an ELF, as 0x..., for a recipe's shell: empty if the ELF has no such symbol
elf_symbol = $(NM) $(1) | awk '$$3 == "$(2)" { print "0x" $$1 }'

$(IMAGE_ELF): $(IMAGE_OBJS) $(IMAGE_LINKER_SCRIPT) $(MEMORY_MAP_LD) $(IMAGE_FLAGS_FILE)
	@echo "--> Linking $(IMAGE)..."
	$(file >$(LINK_OBJECT_LIST),$(IMAGE_OBJS))
	@$(LD) $(LDFLAGS) @$(LINK_OBJECT_LIST)
	@$(OBJCOPY) -O ihex   $@ $(IMAGE_HEX)
	@$(OBJCOPY) -O binary $@ $(IMAGE_BIN)
ifneq ($(IMAGE_HEADER),)
# BM's CRC and signature cover the whole region [code start, code end], not just the bytes the linker emitted. A hex that stops short lets a flasher
# that only rewrites the pages a hex touches leave the previous build's bytes in the untouched tail, breaking that CRC (and BM traps on a bad FBL, or
# falls back to the FBL on a bad APP). The 0xFF fill is what the CRC and signing tools already assume for the gap, so their values are unchanged.
# The addresses are the ones the image was linked to.
	@echo "--> Padding HEX to the whole $(IMAGE) region (0xFF fill)..."
	@header=$$($(call elf_symbol,$@,__$(IMAGE_HEADER)_header_start__)); \
	 start=$$($(call elf_symbol,$@,__$(IMAGE_HEADER)_code_start__)); \
	 end=$$($(call elf_symbol,$@,__$(IMAGE_HEADER)_code_end__)); \
	 if [ -z "$$header" ] || [ -z "$$start" ] || [ -z "$$end" ]; then \
	   echo "--> $@ has no __$(IMAGE_HEADER)_header_start__, _code_start__ or _code_end__ (Common_Src/MEMORY_MAP/memory_map.ld)" >&2; exit 1; \
	 fi; \
	 limit=$$(printf '0x%08X' $$(( end + 1 ))); \
	 $(SREC) $(IMAGE_HEX) -Intel -fill 0xFF $$header $$limit -o $(IMAGE_HEX).tmp -Intel; \
	 mv -f $(IMAGE_HEX).tmp $(IMAGE_HEX); \
	 echo "--> Injecting CRC32 into $(IMAGE) header (HEX file)..."; \
	 $(BUILD_ENV_BIN)/app_crc_injector $(IMAGE_HEX) --output=$(IMAGE_CRC_HEX) --header-addr=$$header --code-start=$$start --code-end=$$end --crc-type=$(IMAGE_CRC_TYPE)$(if $(IMAGE_SIGN_KEY),; \
	 echo "--> Signing firmware ($(IMAGE_SIGN_ALGORITHM))..."; \
	 $(BUILD_ENV_BIN)/app_signer $(IMAGE_CRC_HEX) --output=$(IMAGE_SIGNED_HEX) --header-addr=$$header --code-start=$$start --code-end=$$end --algorithm=$(IMAGE_SIGN_ALGORITHM) --signing-key=$(IMAGE_SIGN_KEY))
endif
	@echo "--> $(IMAGE) image: $(abspath $(IMAGE_OUT_HEX))"

$(IMAGE_MAP): $(IMAGE_ELF)

$(MEM_LINKER_SCRIPT): $(IMAGE_LINKER_SCRIPT) $(MEMORY_MAP_LD)
	@mkdir -p $(@D)
	@{ cat $(MEMORY_MAP_LD); grep -v '^[[:space:]]*INCLUDE[[:space:]]' $(IMAGE_LINKER_SCRIPT); } > $@

memory_stats: $(IMAGE_ELF) $(MEM_LINKER_SCRIPT)
	@echo ""
	@echo "======================================================================"
	@echo "                    $(IMAGE) memory usage for $(IMAGE_BOARD)"
	@echo "======================================================================"
	@$(BUILD_ENV_BIN)/memory_analyser_stm32 $(IMAGE_MAP) $(IMAGE_ELF) $(MEM_LINKER_SCRIPT) --out $(MEM_OUTPUT_FILE) --csv $(MEM_CSV_FILE)
	@ruby $(BUILD_ENV_BIN)/memory_pie_chart $(MEM_CSV_FILE) --output $(MEM_PIE_FILE) --title "$(PROJECT_TITLE) $(IMAGE) memory usage" $(if $(IMAGE_PIE_SKIP),--skip $(IMAGE_PIE_SKIP)) || echo "--> memory_pie_chart failed"

# The same, then the pie charts are opened in the browser (a build only writes the page, it does not open it)
memory_pie_chart: memory_stats
	@-cd $(BUILD_OUT_DIR) && $(OPEN_CMD) $(notdir $(MEM_PIE_FILE)) 2>/dev/null || true

# A table per object file listing every function and its size. Separate from memory_stats as it adds several seconds.
object_stats: $(IMAGE_ELF)
	@$(BUILD_ENV_BIN)/obj_size_analyser $(OBJ_DIR) --out $(OBJECT_SIZE_FILE) > /dev/null
	@echo "--> Per-function sizes written to $(OBJECT_SIZE_FILE)"

-include $(IMAGE_OBJS:.o=.d)

####################################################################################################
# END OF FILE
####################################################################################################
