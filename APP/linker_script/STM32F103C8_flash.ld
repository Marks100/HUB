/*
** STM32F103C8T6 APP partition linker script
**
** Every flash and RAM address is in Common_Src/MEMORY_MAP/memory_map.ld, INCLUDEd below (found through -L, see image.mk): its header has the
** layout (BM, FBL, APP, the VPM page, the datasets and the NVM). Only the APP's own region is linked here. The VPM page, the datasets (the tyre
** pressure table is DATASET0, downloadable through the FBL with a 96 B header and no vector table) and the NVM are not sections of any image.
**
** APP internal layout:
**   .app_header : the first 256 B of the region, the presence pattern + CRC (xCOMMON HEADER.h). Padded to 256 B - required, not cosmetic: the
**                 vector table that follows needs a 256-byte aligned VTOR (59 exception-table entries on this part round up to that).
**                 The CRC at offset +4 is patched by app_crc_injector and the image signed (image.mk)
**   .isr_vector : at __app_code_start__, where BM jumps to
*/

ENTRY(Reset_Handler)

INCLUDE memory_map.ld

_estack = __ram_end__;   /* top of the 20 KB SRAM - the same as BM and the FBL, see SHARED_RAM.h's fixed layout */

_Min_Heap_Size  = 0x0;     /* no heap: nothing in the image allocates (no malloc/_sbrk linked) */
_Min_Stack_Size = 0x400;   /* 1 KB  */

MEMORY
{
    FLASH          (rx)  : ORIGIN = __app_start__, LENGTH = __app_size__
    m_data_shared  (xrw) : ORIGIN = __ram_shared_start__, LENGTH = __ram_shared_size__
    RAM            (xrw) : ORIGIN = __ram_image_start__, LENGTH = __ram_image_size__
}

SECTIONS
{
    /* APP header: presence pattern + CRC, padded to 256 bytes - required, not cosmetic: the
       vector table immediately below needs a 256-byte-aligned VTOR (59 exception-table entries
       on this part round up to that), see HEADER.h.
       The CRC field at offset +4 is patched by app_crc_injector. */
    .app_header :
    {
        . = ALIGN(4);
        KEEP(*(.app_header))
        . = ALIGN(0x100);   /* pad to 256-byte boundary -> next addr = 0x08008100 */
    } >FLASH

    /* Vector table at APP_CODE_START = 0x08008100 */
    .isr_vector :
    {
        . = ALIGN(4);
        __isr_vector_start = .;   /* Read by Reset_Handler to self-relocate VTOR - see
                                     MCU_JUMP_CORTEXM_set_vector_table() */
        KEEP(*(.isr_vector))
        . = ALIGN(4);
    } >FLASH

    ASSERT( ADDR(.isr_vector) == __app_code_start__, "The APP's vector table is not at __app_code_start__: is the header 256 bytes?" )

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
