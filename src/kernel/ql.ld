/* Linker script for the Minix/QL kernel image (flat, text then data+bss,
 * both padded to whole clicks of 256 bytes).  BASE is given by --defsym. */
OUTPUT_FORMAT(elf32-m68k)
ENTRY(ql_start)
SECTIONS
{
  . = BASE;
  .text : { *(.text) *(.text.*) *(.rodata) *(.rodata.*) }
  . = ALIGN(256);
  ql_etext = .;
  .data : { *(.data) *(.data.*) }
  .bss  : { *(.bss) *(.bss.*) *(COMMON) }
  . = ALIGN(256);
  ql_end = .;
  /DISCARD/ : { *(.comment) *(.note*) *(.eh_frame) *(.gnu*) }
}
