/* bad X: provoke a CPU exception: a=address error, i=illegal, d=div by zero */
main(argc, argv) int argc; char **argv;
{
  static char buf[16];
  volatile int zero = 0;
  write(1, "before\n", 7);
  switch (argc > 1 ? argv[1][0] : 'a') {
  case 'a': *(volatile long *) (buf + 1) = 5L; break;
  case 'i': asm volatile (".short 0x4afc"); break;
  case 'd': zero = 10 / zero; break;
  }
  write(1, "survived\n", 9);
}
