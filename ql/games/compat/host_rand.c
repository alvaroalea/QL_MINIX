/* host-side copy of random()/srandom() from compat.c (names changed with -D), used to build adventure's data.c */
static unsigned long rseed = 1;
void srandom(unsigned s) { rseed = s & 0xffffffffUL; }
long random(void)
{
	rseed = (rseed * 1103515245UL + 12345UL) & 0xffffffffUL;
	return (long)((rseed >> 16) & 0x7fff) | ((long)((rseed >> 8) & 0xff) << 15);
}
