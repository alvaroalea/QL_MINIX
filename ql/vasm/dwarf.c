/* dwarf.c - debugging information is not supported in the Minix/QL assembler */
#include "vasm.h"
#include "dwarf.h"

void dwarf_init(struct dwarf_info *di,struct include_path *ip,struct source_file *sf) { }
void dwarf_finish(struct dwarf_info *di) { }
void dwarf_end_sequence(struct dwarf_info *di,section *s) { }
void dwarf_line(struct dwarf_info *di,section *s,source *src) { }
