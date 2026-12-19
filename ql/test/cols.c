/* cols [64|85]: select the console width (ESC [ ? 3 l = 64 columns/8x8 font, ESC [ ? 3 h = 85 columns/6x8 font) */
#include <stdio.h>
#include <stdlib.h>

int main(argc, argv)
int argc;
char **argv;
{
	int n = argc > 1 ? atoi(argv[1]) : 0;

	if (n == 85) fputs("\033[?3h", stdout);
	else if (n == 64) fputs("\033[?3l", stdout);
	else { fputs("usage: cols 64|85\n", stderr); return 1; }
	fflush(stdout);
	return 0;
}
