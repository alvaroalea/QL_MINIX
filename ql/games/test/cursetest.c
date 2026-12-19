/* curses smoke test: draws a frame and a counter, waits for a key (q quits); "cursetest -d" only prints the window setup */
#include <curses.h>

int main(argc, argv)
int argc;
char **argv;
{
	int i, c;
	initscr();
	if (argc > 1) {
		endwin();
		fprintf(stderr, "LINES=%d COLS=%d stdscr=%lx curscr=%lx\n", LINES, COLS, (long) stdscr, (long) curscr);
		fprintf(stderr, "stdscr maxy=%d maxx=%d cury=%d curx=%d begy=%d y=%lx first=%lx last=%lx\n", stdscr->_maxy, stdscr->_maxx, stdscr->_cury, stdscr->_curx, stdscr->_begy, (long) stdscr->_y, (long) stdscr->_firstch, (long) stdscr->_lastch);
		fprintf(stderr, "row0=%lx row1=%lx first0=%d last0=%d\n", (long) stdscr->_y[0], (long) stdscr->_y[1], stdscr->_firstch[0], stdscr->_lastch[0]);
		fprintf(stderr, "CM=%d CL=%d AM=%d CA=%d pfast=%d\n", (int) strlen(CM), (int) strlen(CL), AM, CA, _pfast);
		return 0;
	}
	noecho();
	cbreak();
	clear();
	for (i = 0; i < COLS - 1; i++) { mvaddch(0, i, '-'); mvaddch(LINES - 1, i, '-'); }
	for (i = 0; i < LINES; i++) { mvaddch(i, 0, '|'); mvaddch(i, COLS - 2, '|'); }
	mvprintw(2, 3, "curses test: LINES=%d COLS=%d", LINES, COLS);
	mvaddstr(4, 3, "press keys, q quits");
	refresh();
	for (;;) {
		c = getchar();
		if (c == 'q' || c == EOF) break;
		mvprintw(6, 3, "key %d     ", c);
		move(7, 3);
		refresh();
	}
	endwin();
	return 0;
}
