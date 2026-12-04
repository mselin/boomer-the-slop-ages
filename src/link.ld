OUTPUT_FORMAT("elf32-m68k")
ENTRY(_start)
SECTIONS {
  . = 0;
  .text : { *(.start) *(.text*) *(.rodata*) *(.data*) . = ALIGN(4); }
  __bss_start = .;
  .bss : { *(.bss*) *(COMMON) . = ALIGN(4); }
  __end = .;
  /DISCARD/ : { *(.comment) *(.note*) *(.eh_frame*) }
}
