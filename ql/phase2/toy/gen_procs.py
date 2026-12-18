#!/usr/bin/env python3
"""Generate procs.inc: three register-checking busy processes (asm strings)."""
SCR = 0x20000
out = []
for i in range(3):
    m = [(i + 1) * 0x01010101 + k * 0x00100010 for k in range(9)]  # d3-d7,a2-a5
    regs = ["d3", "d4", "d5", "d6", "d7"]
    chk = []
    load = []
    for k, r in enumerate(regs):
        load.append(f"	move.l	#{m[k]},{r}")
        chk.append(f"	cmp.l	#{m[k]},{r}\n	bne	_p{i}e")
    for k, r in enumerate(["a2", "a3", "a4", "a5"]):
        load.append(f"	move.l	#{m[5+k]},{r}")
        chk.append(f"	move.l	{r},d0\n	cmp.l	#{m[5+k]},d0\n	bne	_p{i}e")
    yld = "	moveq	#1,d0\n	trap	#5\n" if i == 2 else ""
    body = f"""_entry{i}:
{chr(10).join(load)}
_p{i}l:	addq.l	#1,{SCR + 4*i}
{chr(10).join(chk)}
	cmp.l	d3,d3
	nop
	nop
	nop
	beq	_p{i}a
	addq.l	#1,{SCR + 12}
_p{i}a:	cmp.l	d3,d4
	nop
	nop
	nop
	bne	_p{i}b
	addq.l	#1,{SCR + 12}
_p{i}b:
{yld}	bra	_p{i}l
_p{i}e:	addq.l	#1,{SCR + 8}
{chr(10).join(load)}
	bra	_p{i}l
"""
    out.append(body)
asm = "\n".join(out)
lines = ['__asm__(\n"\t.sect\t.text\\n"']
for ln in asm.split("\n"):
    lines.append('"' + ln.replace("\t", "\\t") + '\\n"')
lines.append(");\n")
open("procs.inc", "w").write("\n".join(lines))
