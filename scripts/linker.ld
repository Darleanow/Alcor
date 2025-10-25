ENTRY(_start)

KERNEL_VIRTUAL_BASE = 0xC0000000;
KERNEL_PHYSICAL_BASE = 0x00100000;

SECTIONS
{
    . = KERNEL_PHYSICAL_BASE;
    . += KERNEL_VIRTUAL_BASE;
    
    .text ALIGN(4K) : AT(ADDR(.text) - KERNEL_VIRTUAL_BASE)
    {
        kernel_text_start = .;
        *(.text)
        *(.text.*)
        kernel_text_end = .;
    }
    
    .rodata ALIGN(4K) : AT(ADDR(.rodata) - KERNEL_VIRTUAL_BASE)
    {
        *(.rodata)
        *(.rodata.*)
    }
    
    .data ALIGN(4K) : AT(ADDR(.data) - KERNEL_VIRTUAL_BASE)
    {
        *(.data)
        *(.data.*)
    }
    
    .bss ALIGN(4K) : AT(ADDR(.bss) - KERNEL_VIRTUAL_BASE)
    {
        kernel_bss_start = .;
        *(COMMON)
        *(.bss)
        *(.bss.*)
        kernel_bss_end = .;
    }
    
    kernel_end = .;
    kernel_physical_end = kernel_end - KERNEL_VIRTUAL_BASE;
    
    /DISCARD/ : {
        *(.comment)
        *(.eh_frame)
        *(.note.*)
    }
}
