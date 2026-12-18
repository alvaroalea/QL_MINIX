/* Linker script for Minix/QL user programs: flat, text+data+bss contiguous.
 * BASE is 0 (relocations are relative to the start of text). */
OUTPUT_FORMAT(elf32-m68k)
ENTRY(start)
SECTIONS
{
  . = BASE;
  .text : { *(.text) *(.text.*) *(.rodata) *(.rodata.*) }
  _etext = .;
  .data : { *(.data) *(.data.*) }
  _edata = .;
  .bss  : { *(.bss) *(.bss.*) *(COMMON) }
  . = ALIGN(4);
  _end = .;
  /DISCARD/ : { *(.comment) *(.note*) *(.eh_frame) *(.gnu*) }
}
