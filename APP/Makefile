####################################################################################################
#                              APP - HUB application build system (STM32F103C8)                    #
####################################################################################################
# What the APP is built from (sources.mk), its hardware variants, datasets, combined image, flash pack, tests and release package.
# How an image is built (compile, link, hex, CRC, signing, memory report, clean) is ../Common_Src/image.mk, the same for BM, FBL and APP.
include ../Tool_cfg/GMSL/gmsl
include ../Common_Src/rules.mk

.DEFAULT_GOAL := all

# The board is the APP's alone (rules.mk): its own build folder per variant, and the define. BM and FBL are built once for every board, into their own Build/.
BUILD_OUT_DIR := Build/$(HW_VARIANT)
CFLAGS        += -DHW_VARIANT=$(HW_VARIANT)

####################################################################################################
# Project Configuration
####################################################################################################
PROJECT_NAME                 := APP
VERSION                      := $(subst .,_,$(shell $(BUILD_ENV_BIN)/sVersion -l --yml project.yml))
export VERSION

IMAGE                        := APP
IMAGE_LINKER_SCRIPT          := linker_script/STM32F103C8_flash.ld
IMAGE_PRE_COMPILE            := autoversion
IMAGE_PIE_SKIP               := Shared
AUTOVERSION_FILE             := Src/autoversion.h
IMAGE_CLEAN_EXTRA            := $(AUTOVERSION_FILE)

# BM validates the APP: the xCOMMON HEADER.h header at the start of its region, the CRC of [code start, code end] and a signature over it
# (image.mk). The addresses are memory_map.ld's, read from the ELF.
# SIGN_ALGORITHM must match whatever key/secret type the signing key actually is (see BuildEnv/xBuildEnv/bin/app_signer --help for the ecdsa-p256/
# ed25519/hmac-sha256 options). BM currently verifies with HMAC-SHA256 (BM/Src/bm_main.c, secure_boot_hmac_secret.h): these two must stay in
# lockstep with it and with FBL/Makefile, or every image signs with a scheme BM rejects at boot.
IMAGE_HEADER                 := app
IMAGE_SIGN_ALGORITHM         := hmac-sha256
IMAGE_SIGN_KEY               := ../Tool_cfg/SigningKeys/hmac_secret.txt

# RELEASE=y builds the size-optimised image, a plain make is debuggable (-Og keeps variables live and control flow in source order). The vendored MCAL stays -Os either way.
ifeq ($(RELEASE),y)
    IMAGE_OPTIMISATION       := -Os
else
    IMAGE_OPTIMISATION       := -Og
endif

# FAULT_MGR slot cap, CANTP frame size (rules.mk): the APP's, and the test library's too
CFLAGS                       += $(APP_CFLAGS)

RELEASE_PACKAGE_NAME         := $(RELEASE_PACKAGE_BASE_DIR)/$(PROJECT_TYPE)_$(VERSION)

####################################################################################################
# Output files, beside the image's (image.mk)
####################################################################################################
APP_SREC_FILE                := $(BUILD_OUT_DIR)/$(IMAGE).srec
APP_S19_SIGNED_FILE          := $(BUILD_OUT_DIR)/$(IMAGE)_signed.s19

# The datasets: one block each, built completely by its own script (see the dataset target). The script is given the dataset's source,
# where it starts (its header) and where it ends (its last byte), and its id. These must be the ones in Common_Src/DATASET_CFG/DATASET_config.h
# (and the dataset region of Common_Src/MEMORY_MAP/memory_map.ld).
# A new dataset adds its own block here, its own target under `dataset`, and its signed file to the combined image (variant_image).

# DATASET0: the tyre pressure table
DATASET_TYRE_PRESSURES_GEN   := ../scripts/tyre_dataset_gen
DATASET_TYRE_PRESSURES_INPUT := ../Tool_cfg/TYRE_DATA/tyre_pressures.csv
DATASET_TYRE_PRESSURES_START := 0x0801E800
DATASET_TYRE_PRESSURES_END   := 0x0801F7FF
DATASET_TYRE_PRESSURES_ID    := 0x54595245
DATASET_TYRE_PRESSURES_HEX   := $(BUILD_OUT_DIR)/DATASET_TYRE_PRESSURES_signed.hex

# The images of the other two stages, and the one file that holds all of them: what a programmer flashes on a blank part
BM_IMAGE                     := ../BM/Build/BM.hex
FBL_IMAGE                    := ../FBL/Build/FBL_signed.hex
COMBINED_IMAGE               := $(BUILD_OUT_DIR)/BM_FBL_APP_combined.hex

# EOL (End-of-Line) data injection
EOL_CONFIG                   := ../Tool_cfg/EOL/eol_config.yml
EOL_INJECTOR                 := ../Tool_cfg/EOL/inject_eol_data
FINAL_IMAGE_WITH_EOL         := $(BUILD_OUT_DIR)/BM_FBL_APP_with_EOL.hex

# Flash pack
FLASH_PACK_SCRIPT            := ../scripts/create_flash_pack
FLASH_PACK_PROFILE           := ../Tool_cfg/CANFLASH/hub_bootloader.json
FLASH_PACK_SEEDKEY           := ../Tool_cfg/CANFLASH/seedkeydll/seedkey.dll
FLASH_PACK_OUTPUT            := $(BUILD_OUT_DIR)/$(PROJECT_NAME)_$(VERSION).flashpack

####################################################################################################
# Sources
####################################################################################################
# The APP's sources and include paths: sources.mk
include sources.mk
IMAGE_C_SRCS                 := $(APP_FW_SRCS)
IMAGE_MCAL_C_SRCS            := $(APP_MCAL_SRCS)
IMAGE_INCLUDES               := $(APP_INCLUDES)

include ../Common_Src/image.mk

####################################################################################################
#                                  Phony Targets Declaration                                       #
####################################################################################################
.PHONY: all rebuild build_clean total_clean app_build app_rebuild gen_lcov_report image_build
.PHONY: $(BM_IMAGE) $(FBL_IMAGE) full_image_with_eol
.PHONY: test_clean test_unit_all test_sw_all cov_report
.PHONY: doxygen doxygen_clean
.PHONY: doc_functions doc_functions_clean
.PHONY: list analyse_app_mapfile tree files
.PHONY: autoversion warnings_parser
.PHONY: release_package mux_dbc dataset dataset_tyre_pressures

####################################################################################################
#                      All (Default) Target and other Build Targets                                #
####################################################################################################
MUX_DBC_SCRIPT  := ../scripts/generate_mux_dbc.rb
MUX_DBC_OUTPUT  := ../Tool_cfg/DBC/mux_debug.dbc

####################################################################################################
#                                  Hardware Variant Targets                                        #
####################################################################################################
# Each variant builds the APP into its own Build/<VARIANT>. BM and FBL are the same for every board: built once, into their own Build/.
#   app_build            APP only, every variant
#   all                  everything for every variant: BM, FBL, APP, the dataset, the combined image and the flash pack
#   variant_<name>       everything for the one variant
#   app_variant          APP only for the variant of this make (SUPER_PILL unless HW_VARIANT is given)
HW_VARIANTS := SUPER_PILL BLUE_PILL
.PHONY: app_variant variant_super_pill variant_blue_pill variant_image

# The image and its memory report (image.mk), the S-record files, then the compiler's warnings and the build's time
app_variant: image_build
	@$(SREC) $(IMAGE_HEX) -Intel -o $(APP_SREC_FILE) -Motorola
	@echo "--> Converting signed HEX to S19 format..."
	@$(SREC) $(IMAGE_SIGNED_HEX) -Intel -o $(APP_S19_SIGNED_FILE) -Motorola -address-length=4
	@$(BUILD_ENV_BIN)/cc_warning_parser $(COMPILER_OUTPUT)
	@$(BUILD_ENV_BIN)/build_timer $(BUILD_OUT_DIR)/build_time.csv $(START_TIME)
	@echo "--> Output files generated in: $(realpath $(BUILD_OUT_DIR))"

app_build:
	@for v in $(HW_VARIANTS); do $(MAKE) app_variant HW_VARIANT=$$v || exit 1; done

app_rebuild: build_clean app_build

all: variant_super_pill variant_blue_pill

variant_super_pill:
	$(MAKE) variant_image HW_VARIANT=SUPER_PILL

variant_blue_pill:
	$(MAKE) variant_image HW_VARIANT=BLUE_PILL

gen_lcov_report: cov_report

mux_dbc:
	@ruby $(MUX_DBC_SCRIPT) Src ../xCOMMON_MODULES/Src --ids Src/cfg/MUX_ids.h --output $(MUX_DBC_OUTPUT)

rebuild: app_rebuild

# Build BM first to ensure it's available before APP links/combines
$(BM_IMAGE):
	@$(MAKE) -C ../BM bm_build

$(FBL_IMAGE):
	@$(MAKE) -C ../FBL fbl_build

# One target per dataset, each downloadable on its own through FBL. The dataset's script does all of it: builds the image from its source between
# its start and end, writes its id, then adds the CRC and signature. `dataset` makes them all.
dataset: dataset_tyre_pressures

dataset_tyre_pressures:
	@mkdir -p $(BUILD_OUT_DIR)
	@echo "--> Building DATASET_TYRE_PRESSURES from $(notdir $(DATASET_TYRE_PRESSURES_INPUT))..."
	@ruby $(DATASET_TYRE_PRESSURES_GEN) $(DATASET_TYRE_PRESSURES_INPUT) --start=$(DATASET_TYRE_PRESSURES_START) --end=$(DATASET_TYRE_PRESSURES_END) --dataset-id=$(DATASET_TYRE_PRESSURES_ID) --output=$(DATASET_TYRE_PRESSURES_HEX)
	@echo "--> $(notdir $(DATASET_TYRE_PRESSURES_HEX)) (signed - download via FBL)"

# The full image of the one variant this make is for: BM, FBL, APP and the datasets, the combined image and the flash pack
variant_image: $(BM_IMAGE) $(FBL_IMAGE) app_variant dataset
	@$(SREC) $(BM_IMAGE) -Intel --multiple $(FBL_IMAGE) -Intel --multiple $(IMAGE_SIGNED_HEX) -Intel --multiple $(DATASET_TYRE_PRESSURES_HEX) -Intel --multiple -o $(COMBINED_IMAGE) -intel
	@echo "--> Combined image created: $(COMBINED_IMAGE)"
	@echo "--> Contains: BM + FBL + APP + DATASET_TYRE_PRESSURES ($(DATASET_TYRE_PRESSURES_START)-$(DATASET_TYRE_PRESSURES_END)), at the addresses of Common_Src/MEMORY_MAP/memory_map.ld"
	@echo "--> Generating flash pack..."
	@ruby -S $(FLASH_PACK_SCRIPT) $(FLASH_PACK_PROFILE) $(IMAGE_SIGNED_HEX) \
		--output=$(FLASH_PACK_OUTPUT) \
		--security=$(FLASH_PACK_SEEDKEY) \
		--sw-version=$(VERSION) \
		|| echo "WARNING: create_flash_pack failed — pack not generated"
	@echo "--> $(notdir $(FLASH_PACK_OUTPUT)) (flash pack)"

full_image_with_eol: variant_image
	@echo "--> Injecting EOL data from $(EOL_CONFIG)..."
	@ruby $(EOL_INJECTOR) inject $(COMBINED_IMAGE) $(EOL_CONFIG) --output=$(FINAL_IMAGE_WITH_EOL)
	@echo "--> Final production image: $(realpath $(FINAL_IMAGE_WITH_EOL))"


build_clean:
	@rm -fr Build $(AUTOVERSION_FILE)
	@echo "--> $(PROJECT_NAME) Build Cleaned..."

####################################################################################################
#                                  Ceedling test target & rules                                    #
####################################################################################################
# YML FILES for test configuration - run from test/
UNIT_TEST_YML 	 := unit_project.yml
SW_TEST_YML 	 := sw_test_project.yml
CEEDLING_COV_DIR := test/CodeCoverage

# Define unwanted file patterns for coverage exclusion (as separate excludes)
EXCLUDE_TEST     := --exclude '.*test_.*'
EXCLUDE_TMD      := --exclude '.*TMD_.*'
EXCLUDE_UNITY    := --exclude '.*unity.*'
EXCLUDE_TEST_DIR := --exclude '.*/test/.*'
GCOVR_EXCLUDES   := $(EXCLUDE_TEST) $(EXCLUDE_TMD) $(EXCLUDE_UNITY) $(EXCLUDE_TEST_DIR)

# Where gcovr looks for coverage data: Ceedling's own build, and the instrumented library's objects when there are any
GCOVR_SEARCH     := test/build

$(CEEDLING_COV_DIR):
	@mkdir -p $(CEEDLING_COV_DIR)

# Coverage report generation - works for both single tests and all tests
cov_report: $(CEEDLING_COV_DIR)
	@echo "--> Generating Code Coverage Report..."
	@$(GCOVR_EXE) $(GCOVR_EXCLUDES) --root .. --txt-metric branch --merge-mode-functions=merge-use-line-0 --html-details --gcov-ignore-errors=no_working_dir_found -o $(CEEDLING_COV_DIR)/coverage.html $(GCOVR_SEARCH)
	@$(GCOVR_EXE) $(GCOVR_EXCLUDES) --root .. --txt-metric branch --merge-mode-functions=merge-use-line-0 --cobertura-pretty --gcov-ignore-errors=no_working_dir_found --cobertura $(CEEDLING_COV_DIR)/example_cobertura.xml $(GCOVR_SEARCH)
	@echo "--> Launching HTML..."
	@-cd $(CEEDLING_COV_DIR) && $(OPEN_CMD) coverage.html 2>/dev/null || true

# Cleans up any generated files from tests
test_clean: 
	@echo "--> Cleaning test artifacts..."
	@-cd test && ceedling --project=$(UNIT_TEST_YML) clobber > /dev/null 2>&1
	@-cd test && ceedling --project=$(SW_TEST_YML) clobber > /dev/null 2>&1
	@$(MAKE) -C test/build_system clean
	@rm -fr $(CEEDLING_COV_DIR)
	@echo "--> Test Cleaned!"

# make test_X.test runs one test - the form the VS Code task uses. A unit test also gets its coverage report.
# A common-module unit test is run by xCOMMON_MODULES' own Makefile; an APP unit test (test/unit_tests, UNIT_TEST_YML,
# none yet), or else a software test (test/sw_tests, SW_TEST_YML), is run here. Ceedling reports an unknown name.
# A software test is an end to end test of the whole APP, not a measure of one module: no coverage is shown for it
%.test: $(CEEDLING_COV_DIR)
	@if [ -f ../xCOMMON_MODULES/test/unit_tests/$*.c ]; then \
	  $(MAKE) -C ../xCOMMON_MODULES $@; \
	elif [ -f test/unit_tests/$*.c ]; then \
	  ( cd test && ceedling --project=$(UNIT_TEST_YML) gcov:$*.c ) && $(MAKE) cov_report; \
	else \
	  rc=0; ( cd test && ceedling --project=$(SW_TEST_YML) test:$*.c ) || rc=$$?; \
	  $(MAKE) --no-print-directory test_report; exit $$rc; \
	fi

# All unit tests: the common modules' (xCOMMON_MODULES/test/unit_tests), run by their own Makefile, then APP's own
# (test/unit_tests). Fails if any does.
test_unit_all:
	@echo "Running all unit tests"
	@$(MAKE) -C ../xCOMMON_MODULES test_all
	@cd test && ceedling --project=$(UNIT_TEST_YML) gcov:all
	@$(MAKE) cov_report

# The dark PASS/FAIL page, written beside Ceedling's own tests_report.html from the same run's JUnit file
# (scripts/test_report). A problem making it never fails the tests: the run's exit code is the tests' own.
SW_TEST_JUNIT_XML := test/build/artifacts/test/junit_tests_report.xml
.PHONY: test_report
test_report:
	@ruby ../scripts/test_report $(SW_TEST_JUNIT_XML) --title "HUB software tests" || echo "--> test_report failed"

# All software tests (no coverage: see %.test)
test_sw_all:
	@echo "Running all software tests"
	@rc=0; ( cd test && ceedling --project=$(SW_TEST_YML) test:all ) || rc=$$?; $(MAKE) --no-print-directory test_report; exit $$rc

####################################################################################################
#                                  Doxygen targets & rules                                         #
####################################################################################################
DOXYGEN_CONFIG := ../Tool_cfg/Doxygen/Doxygen_config
DOXYGEN_EXE    := doxygen
DOXYGEN_OUTPUT := doc/doxygen

doxygen:
	@echo "--> Running Doxygen..."
	@mkdir -p $(DOXYGEN_OUTPUT)
	@$(DOXYGEN_EXE) -b $(DOXYGEN_CONFIG)
	@cd $(DOXYGEN_OUTPUT) && find -type f \( -name '*.md5' -o -name '*.map' -o -name '*globals*' -o -name '*dir_*' \) -print0 | xargs -0 rm -f
	@-$(OPEN_CMD) doc/doxygen/html/index.html 2>/dev/null || true

# Cleans up any generated files from doxygen
doxygen_clean:
	@echo "--> Cleaning doxygen..."
	@rm -rf $(DOXYGEN_OUTPUT)/*

####################################################################################################
#                                  Miscellaneous targets & rules                                   #
####################################################################################################
# Every target named in the makefiles, pattern rules like %.test included
list:
	@echo "--> Available Targets:"
	@grep -hoiE '^[a-z%][a-z0-9_.%-]*:' $(filter-out %.d,$(MAKEFILE_LIST)) | tr -d : | sort -u

# The APP's map file in the AMAP viewer (the debug sections are left out of it)
analyse_app_mapfile: $(IMAGE_MAP)
	@sed '/debug/d' $(IMAGE_MAP) > $(IMAGE_MAP)_stripped
	@amap $(IMAGE_MAP)_stripped

# From the repo root (the parent of APP), where file_list.txt is written too
tree:
	@cd .. && cmd //c "tree /a" | tee file_list.txt

files:
	@cd .. && cmd //c "tree /a /f" | tee file_list.txt

# Generates Src/autoversion.h from project.yml (major.minor.patch + current git SHA), before any source is compiled: VER.c includes it
autoversion:
	@$(BUILD_ENV_BIN)/sVersion -a Src --yml project.yml && echo "--> Generating autoversion header file..."

total_clean: test_clean build_clean doxygen_clean
	@$(MAKE) -C ../BM bm_clean
	@$(MAKE) -C ../FBL fbl_clean
	@rm -fr Build ../BM/Build ../FBL/Build
	@echo "--> Total clean complete!"

# The compiler's warnings of the last build, grouped by file
warnings_parser: $(IMAGE_ELF)
	@$(BUILD_ENV_BIN)/cc_warning_parser $(COMPILER_OUTPUT)

release_package:
	@echo "======================================================================"
	@echo "--> Creating release package $(VERSION)..."
	@echo "======================================================================"
	@-rm -fr $(RELEASE_PACKAGE_BASE_DIR)
	@mkdir -p $(RELEASE_PACKAGE_NAME) $(RELEASE_PACKAGE_NAME)/reports $(RELEASE_PACKAGE_NAME)/function_docs
	@echo "--> Step 1/8: Clean build environment..." 
	@$(MAKE) total_clean
	@echo ""
	@echo "--> Step 2/8: Building every variant (BM, FBL, APP, dataset, images)..."
	@$(MAKE) all
	@echo ""
	@echo "--> Step 3/8: Generating memory statistics..."
	@$(MAKE) memory_stats >/dev/null 2>&1
	@echo ""
	@echo "--> Step 4/8: Generating Doxygen documentation..."
	@-$(MAKE) doxygen || echo "Warning: doxygen step failed - skipping"
	@echo ""
	@echo "--> Step 5/8: Generating function documentation..."
	@-$(MAKE) doc_functions || echo "Warning: doc_functions step failed - skipping"
	@echo ""
	@echo "--> Step 6/8: Generating cyclomatic complexity analysis..."
	@ruby -S complexity_scanner . --threshold=0 --sort --html=$(RELEASE_PACKAGE_NAME)/reports/complexity_report.html --csv=$(RELEASE_PACKAGE_NAME)/reports/complexity_report.csv --exclude=test,FREERTOS,Build,build 2>&1 || echo "Warning: complexity_scanner not available"
	@echo ""
	@echo "--> Step 7/8: Copying build artifacts..."
	@cp -r $(BUILD_OUT_DIR)/. $(RELEASE_PACKAGE_NAME) 2>/dev/null || echo "Warning: build artifact copy failed (build may have been incomplete)"
	@-find $(RELEASE_PACKAGE_NAME)/object_files/ -type f -name '*.d' -delete -o -name '*.su' -delete 2>/dev/null || true
	@-cp -r $(DOXYGEN_OUTPUT) $(RELEASE_PACKAGE_NAME)
	@echo "--> Step 8/8: Generating comprehensive analysis reports..."
	@echo "   --> Source code statistics..."
	@ruby -S source_line_counter --dir Src ../Common_Src ../xCOMMON_MODULES/Src > $(RELEASE_PACKAGE_NAME)/reports/source_statistics.txt 2>&1 || echo "Warning: source_line_counter not available"
	@echo "   --> TODO/FIXME analysis..."
	@ruby -S code_marker_scanner --html=$(RELEASE_PACKAGE_NAME)/reports/code_markers.html --stats Src ../Common_Src ../xCOMMON_MODULES/Src > $(RELEASE_PACKAGE_NAME)/reports/code_markers_summary.txt 2>&1 || echo "Warning: code_marker_scanner not available"
	@echo "   --> Copying analysis reports..."
	@-cp $(COMPILER_OUTPUT) $(RELEASE_PACKAGE_NAME)/reports/compiler_warnings.txt 2>/dev/null
	@-cp $(MEM_OUTPUT_FILE) $(RELEASE_PACKAGE_NAME)/reports/memory_analysis_full.txt 2>/dev/null
	@-cp $(OBJECT_SIZE_FILE) $(RELEASE_PACKAGE_NAME)/reports/object_sizes.txt 2>/dev/null
	@-cp build_time.csv $(RELEASE_PACKAGE_NAME)/reports/build_time.csv 2>/dev/null
	@echo "   --> Copying function documentation..."
	@-find Src ../Common_Src ../xCOMMON_MODULES/Src -name '*_Documentation.html' -exec cp {} $(RELEASE_PACKAGE_NAME)/function_docs/ \; 2>/dev/null
	@-find Src ../Common_Src ../xCOMMON_MODULES/Src -name '*_Documentation.docx' -exec cp {} $(RELEASE_PACKAGE_NAME)/function_docs/ \; 2>/dev/null
	@-cp version.svg $(RELEASE_PACKAGE_NAME)/ 2>/dev/null
	@-cp ../.github/badges/version.svg $(RELEASE_PACKAGE_NAME)/ 2>/dev/null
	@-cp ../README.md $(RELEASE_PACKAGE_NAME)/
	@echo "   --> Generating checksums..."
	@-find $(RELEASE_PACKAGE_NAME) -type f -print0 | sort -z | xargs -0 sha1sum > $(RELEASE_PACKAGE_NAME)/chksum.txt 2>/dev/null || echo "Warning: checksum generation failed"
	@echo "   --> Creating ZIP archive..."
	@cd $(RELEASE_PACKAGE_BASE_DIR) && $(ZIP) a "$(notdir $(RELEASE_PACKAGE_NAME)).zip" ./* > /dev/null || echo "Warning: ZIP creation failed"
	@-rm -fr $(RELEASE_PACKAGE_NAME)
	@echo ""
	@echo "======================================================================"
	@echo "✅ Release package step completed (check warnings above for any skipped steps)"
	@echo "======================================================================"
	@echo "Location: $(RELEASE_PACKAGE_BASE_DIR)/$(notdir $(RELEASE_PACKAGE_NAME)).zip"
	@echo ""

####################################################################################################
# Documentation Generation
####################################################################################################
# Every C file of the project and the common modules. xargs batches the list (all at once is far over the
# Windows command-line limit); only the tool's failure lines are shown, it prints several lines per file
doc_functions:
	@echo "Generating function documentation for all C files..."
	@find Src ../Common_Src ../xCOMMON_MODULES/Src -name '*.c' ! -path '*/test/*' ! -path '*/FREERTOS/*' \
	  ! -path '*/CRYPTO/BearSSL/*' ! -path '*/CRYPTO/micro-ecc/*' ! -path '*/CRYPTO/ED25519/*' \
	  ! -path '*/JSON/tinyjson.c' ! -path '*/stm32g4xx/*' \
	  | xargs -s 6000 c_function_documenter | grep -E 'Error|Failed' || true

doc_functions_clean:
	@echo "--> Cleaning function documentation files..."
	@find Src ../Common_Src ../xCOMMON_MODULES/Src -name '*_Documentation.html' -delete 2>/dev/null
	@find Src ../Common_Src ../xCOMMON_MODULES/Src -name '*_Documentation.docx' -delete 2>/dev/null
	@echo "--> Documentation files cleaned!"

-include $(TARGET_DEPS)
