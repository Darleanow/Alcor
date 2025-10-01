ENTRY(_start)

SECTIONS
{
    . = 0x10000;
    
    .text : {
        *(.text)
    }
    
    .rodata : {
        *(.rodata*)
    }
    
    .data : {
        *(.data)
    }
    
    .bss : {
        *(.bss)
        *(COMMON)
    }
    
    kernel_end = .;
    
    . = ALIGN(4096);
    boot_info_addr = .;
}
