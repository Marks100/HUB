/***************************************************************************************************
*  memory_map.ld - every flash and RAM address of the STM32F103C8 (HUB), set once
*
*  The linker scripts of BM, FBL and APP INCLUDE this file (found through -L, see image.mk) and build their MEMORY regions from
*  these symbols only. Flash is 128 KB: the part is a "C8" (64 KB nominal) that is physically 128 KB silicon, a known STM32F103
*  binning quirk, confirmed by reading F_SIZE at 0x1FFFF7E0.
*
*    0x08000000  BM          8 KB:   the boot manager. It checks the FBL and the APP and jumps to one of them
*    0x08002000  FBL         24 KB:  the field bootloader. Its 256-byte header, then its vector table at 0x08002100
*    0x08008000  APP         89 KB:  its 256-byte header, then its vector table at 0x08008100
*    0x0801E400  VPM         1 KB:   the variant parameter page (VPM_COMMON.h). Not in any image: the APP keeps writes for it in the NVM and the
*                                    FBL makes them at the next start
*    0x0801E800  DATASETS    4 KB:   field-downloadable through the FBL, each with a 96-byte header (no vector table). BM validates them
*                                    informationally only. DATASET_config.h holds the table of them; DATASET0 (the tyre pressures) is all of it today
*    0x0801F800  NVM         2 KB:   NVM_GEN2's two flip-flop pages, shared by the FBL and the APP (see NVM_GEN2/README.md)
*    0x08020000  end of flash
*
*    0x20000000  shared RAM  32 bytes: SHARED_RAM, the BM/FBL/APP handoff, kept across the jumps and resets between the images
*    0x20000020  RAM         the rest of the 20 KB, used in full by whichever image runs
*
*  The header of the FBL and of the APP is xCOMMON HEADER.h's: the build puts the CRC of [code start, code end] in it and signs it, and BM
*  checks both before it jumps. Code end is the last byte of the region, inclusive. The vector table needs 256-byte alignment on this part
*  (59 vectors), which is why the header is 256 bytes.
*
*  One symbol a line, and only + and -: memory_analyser_stm32 reads these lines to size the regions (image.mk gives it the linker script
*  with this file in place of the INCLUDE).
*
*  What this file does not set: NVM_BASE_ADDRESS and NVM_TOTAL_SIZE in Common_Src/PROJ_CONFIG/PROJ_config.h, and the datasets' addresses in
*  Common_Src/DATASET_CFG/DATASET_config.h (and APP/Makefile's DATASET_*_START/END): C and make cannot read a linker symbol at compile
*  time. Keep them equal to __nvm_region_start__ and __dataset_start__ here.
***************************************************************************************************/

/* Flash */
__flash_start__          = 0x08000000;
__flash_size__           = 0x20000;
__flash_end__            = __flash_start__ + __flash_size__;

__bm_start__             = __flash_start__;
__bm_size__              = 0x2000;

__fbl_start__            = __bm_start__ + __bm_size__;
__fbl_size__             = 0x6000;

__app_start__            = __fbl_start__ + __fbl_size__;
__app_size__             = 0x16400;

__vpm_start__            = __app_start__ + __app_size__;
__vpm_size__             = 0x400;

__dataset_start__        = __vpm_start__ + __vpm_size__;
__dataset_size__         = 0x1000;

__nvm_region_start__     = __dataset_start__ + __dataset_size__;
__nvm_region_size__      = __flash_end__ - __nvm_region_start__;

/* The FBL's and the APP's header, vector table (code start) and last byte (code end) */
__image_header_size__    = 0x100;

__fbl_header_start__     = __fbl_start__;
__fbl_code_start__       = __fbl_start__ + __image_header_size__;
__fbl_code_end__         = __fbl_start__ + __fbl_size__ - 1;

__app_header_start__     = __app_start__;
__app_code_start__       = __app_start__ + __image_header_size__;
__app_code_end__         = __app_start__ + __app_size__ - 1;

/* RAM */
__ram_start__            = 0x20000000;
__ram_size__             = 0x5000;
__ram_end__              = __ram_start__ + __ram_size__;

__ram_shared_start__     = __ram_start__;
__ram_shared_size__      = 0x20;

__ram_image_start__      = __ram_shared_start__ + __ram_shared_size__;
__ram_image_size__       = __ram_size__ - __ram_shared_size__;
