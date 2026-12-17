/*
** STM32F103C8T6 Boot Manager linker script
**
** Every flash and RAM address is in Common_Src/MEMORY_MAP/memory_map.ld, INCLUDEd below (found through -L, see image.mk): its header has the
** layout. BM is the first 8 KB of flash. It links none of the FBL, APP, VPM, dataset or NVM regions, but it validates the FBL and the APP: the
** __fbl_* and __app_* symbols memory_map.ld defines are the constants BM's bm_config_s is built from, and the same ones the build puts the CRC
** and signature over. The datasets are not here: their addresses are Common_Src/DATASET_CFG/DATASET_config.h's, which BM, the FBL and the APP
** all build their dataset table from.
**
** Convention (shared by BM.h, FBL.h and the build): *_header_start__ is the first byte of a region, *_code_start__ the first byte of code,
** *_code_end__ the LAST VALID BYTE (inclusive) - bm_code_length()/FBL_calc_region_length() add +1 to get a byte count.
**
** Header size differs by region: the APP and FBL headers are 256 B (code at header+0x100) because their vector tables need a 256-byte aligned
** VTOR (see HEADER.h). Datasets have no vector table, so their header is 96 B (code at header+0x60): 76 B (0x4C) used by app_crc_injector/
** app_signer's hardcoded offsets, then the dataset id (HEADER.h), +16 B reserved. The dataset hexes are built by APP/Makefile's `dataset`
** target - no image compiles a dataset .app_header section.
*/

ENTRY(Reset_Handler)

INCLUDE memory_map.ld

_estack = __ram_end__;   /* top of the 20 KB SRAM */

_Min_Heap_Size  = 0x0;     /* BM does not use a heap */
_Min_Stack_Size = 0x400;   /* 1 KB */

MEMORY
{
    FLASH          (rx)  : ORIGIN = __bm_start__, LENGTH = __bm_size__
    m_data_shared  (xrw) : ORIGIN = __ram_shared_start__, LENGTH = __ram_shared_size__
    RAM            (xrw) : ORIGIN = __ram_image_start__, LENGTH = __ram_image_size__
}

SECTIONS
{
    .isr_vector :
    {
        . = ALIGN(4);
        __isr_vector_start = .;   /* Read by Reset_Handler to self-relocate VTOR - see
                                     MCU_JUMP_CORTEXM_set_vector_table() */
        KEEP(*(.isr_vector))
        . = ALIGN(4);
    } >FLASH

    .text :
    {
        . = ALIGN(4);
        *(.text)
        *(.text*)
        *(.glue_7)
        *(.glue_7t)
        *(.eh_frame)
        KEEP(*(.init))
        KEEP(*(.fini))
        . = ALIGN(4);
        _etext = .;
    } >FLASH

    .rodata :
    {
        . = ALIGN(4);
        *(.rodata)
        *(.rodata*)
        . = ALIGN(4);
    } >FLASH

    .ARM.extab : { *(.ARM.extab* .gnu.linkonce.armextab.*) } >FLASH
    .ARM :
    {
        __exidx_start = .;
        *(.ARM.exidx*)
        __exidx_end = .;
    } >FLASH

    .preinit_array :
    {
        PROVIDE_HIDDEN(__preinit_array_start = .);
        KEEP(*(.preinit_array*))
        PROVIDE_HIDDEN(__preinit_array_end = .);
    } >FLASH

    .init_array :
    {
        PROVIDE_HIDDEN(__init_array_start = .);
        KEEP(*(SORT(.init_array.*)))
        KEEP(*(.init_array*))
        PROVIDE_HIDDEN(__init_array_end = .);
    } >FLASH

    .fini_array :
    {
        PROVIDE_HIDDEN(__fini_array_start = .);
        KEEP(*(SORT(.fini_array.*)))
        KEEP(*(.fini_array*))
        PROVIDE_HIDDEN(__fini_array_end = .);
    } >FLASH

    /* BM/FBL/APP handoff - NOLOAD, must survive a soft reset (BM jumping to APP and back), so
       it is deliberately not zeroed by startup the way .bss is - see SHARED_RAM.h. */
    .noinit_shared (NOLOAD) :
    {
        . = ALIGN(4);
        KEEP(*(.noinit_shared))
        . = ALIGN(4);
    } >m_data_shared

    _sidata = LOADADDR(.data);

    .data :
    {
        . = ALIGN(4);
        _sdata = .;
        *(.data)
        *(.data*)
        . = ALIGN(4);
        _edata = .;
    } >RAM AT> FLASH

    . = ALIGN(4);
    .bss :
    {
        _sbss = .;
        __bss_start__ = _sbss;
        *(.bss)
        *(.bss*)
        *(COMMON)
        . = ALIGN(4);
        _ebss = .;
        __bss_end__ = _ebss;
    } >RAM

    ._user_heap_stack :
    {
        . = ALIGN(4);
        PROVIDE(end = .);
        PROVIDE(_end = .);
        . = . + _Min_Heap_Size;
        . = . + _Min_Stack_Size;
        . = ALIGN(4);
    } >RAM

    /DISCARD/ :
    {
        libc.a(*)
        libm.a(*)
        libgcc.a(*)
    }

    .ARM.attributes 0 : { *(.ARM.attributes) }
}
