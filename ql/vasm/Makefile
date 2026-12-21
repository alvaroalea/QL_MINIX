# host build (to test the trimmed assembler); the QL build is ../build_as.sh
CC = gcc
CFLAGS = -c -std=c90 -g -Wno-long-long -DUNIX -DOUTMINIX -DSRCREADINC=0x2000 -DSYMHTABSIZE=0x400 -DMNEMOHTABSIZE=0x200 -DMACROHTABSIZE=0x40 -DSTRUCTHTABSIZE=0x40 -I. -Icpus/m68k -Isyntax/std
SRCS = vasm atom expr symtab symbol error parse reloc hugeint cond listing source supp dwarf osdep output_minix
O = /tmp/vasm-host
all:
	mkdir -p $(O)
	for f in $(SRCS); do $(CC) $(CFLAGS) $$f.c -o $(O)/$$f.o || exit 1; done
	$(CC) $(CFLAGS) cpus/m68k/cpu.c -o $(O)/cpu.o && $(CC) $(CFLAGS) syntax/std/syntax.c -o $(O)/syntax.o
	$(CC) -o $(O)/as $(SRCS:%=$(O)/%.o) $(O)/cpu.o $(O)/syntax.o -lm
