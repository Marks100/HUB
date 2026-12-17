/*
** STM32F103C8T6 Field Bootloader (FBL) linker script
**
** Every flash and RAM address is in Common_Src/MEMORY_MAP/memory_map.ld, INCLUDEd below (found through -L, see image.mk): its header has the
** layout. The FBL is the 24 KB after BM. It writes the APP and the datasets, which it does not link: __app_header_start__ and __app_code_end__
** are constants INTEGRATION_STUBS.c's fbl_config_s is built from, the same symbols BM validates the APP by. Every *_code_end__ is inclusive (last
** valid byte). The datasets it writes into are DATASET_config.h's, not symbols.
**
**   .app_header : the FBL's own header, presence pattern + CRC, padded to 256 bytes - required, not cosmetic: see the APP's linker script / HEADER.h
**                 (VTOR alignment for this part's 59-entry vector table). The CRC field is patched by app_crc_injector and the image is signed;
**                 BM validates both before jumping here (BM.c's BM_jump_to_fbl()).
**   .isr_vector : at __fbl_code_start__, the header's 256 bytes on
**
** The VPM page after the APP: the FBL makes the writes the APP kept in the NVM at its start (VPM_SERVER.h); a download never touches it.
** The NVM (NVM_GEN2's two flip-flop partitions) is shared by the FBL and the APP via separate block ID ranges, see NVM_GEN2/README.md.
*/

ENTRY(Reset_Handler)

INCLUDE memory_map.ld

_estack = __ram_end__;   /* top of the 20 KB SRAM - the same as BM and the APP, so a soft reset between stages never needs a different stack pointer */

_Min_Heap_Size  = 0x0;
_Min_Stack_Size = 0x400;   /* 1 KB */

MEMORY
{
    FLASH          (rx)  : ORIGIN = __fbl_start__, LENGTH = __fbl_size__
    m_data_shared  (xrw) : ORIGIN = __ram_shared_start__, LENGTH = __ram_shared_size__
    RAM            (xrw) : ORIGIN = __ram_image_start__, LENGTH = __ram_image_size__
}

SECTIONS
{
    /* FBL header: presence pattern + CRC, padded to 256 bytes - required, not cosmetic: see
       APP's own linker script comment / HEADER.h for why (VTOR alignment for this part's 59-
       entry vector table). The CRC field is patched by app_crc_injector, BM validates it before
       jumping here (see BM.c's BM_jump_to_fbl()). */
    .app_header :
    {
        . = ALIGN(4);
        KEEP(*(.app_header))
        . = ALIGN(0x100);   /* pad to 256-byte boundary -> next addr = 0x08002100 */
    } >FLASH

    .isr_vector :
    {
        . = ALIGN(4);
        __isr_vector_start = .;   /* Read by Reset_Handler to self-relocate VTOR - see
                                     MCU_JUMP_CORTEXM_set_vector_table() */
        KEEP(*(.isr_vector))
        . = ALIGN(4);
    } >FLASH

    ASSERT( ADDR(.isr_vector) == __fbl_code_start__, "The FBL's vector table is not at __fbl_code_start__: is the header 256 bytes?" )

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

    /* BM/FBL/APP handoff - NOLOAD, must survive a soft reset, so it is deliberately not zeroed
       by startup the way .bss is - see SHARED_RAM.h. */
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
