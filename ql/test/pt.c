#include <stdio.h>
main()
{
  printf("A:%s|%d|%ld|%x|%c\n", "abc", 5, 70000L, 255, 'z');
  printf("B:%-8.8s|%5d|%8ld\n", "hello", 42, 123456L);
  printf("C:%s\n", (char *)0);
  return 0;
}
