/* menu [-lLOAD] [-sSELECT] [-fFONT] [-dDELIM] [-nNAME] [FILE...]: load a menu for the middle
 * button.  It does the same as the shell script of MGR (clients/portable/sh/menu), which needs a complete awk.
 *
 * A line of FILE is "ITEM<delim>ACTION" (the delimiter is a tab, and there can be several); an
 * action that ends in \c is sent without a carriage return.  Special lines: delim=C (the first line),
 * pos=N (a new menu starts, number N), font=N, name=TITLE (a line that can not be chosen).
 * Examples: /usr/mgr/menus. */
#include <mgr/mgr.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define MAX 2000
static char items[MAX], actions[MAX], title[200];
static int font = 7, named, count;
static int ni, na;

static void add(buf, n, s, len) char *buf; int *n; char *s; int len;
{
	if (*n + len >= MAX) { fprintf(stderr, "menu: too long\n"); exit(1); }
	memcpy(buf + *n, s, len);
	*n += len;
}

/* send the menu: a separator, the items, the actions, a separator */
static void flush(pos) int pos;
{
	int len, extra = 0;

	if (count > 0) {
		if (!named && title[0]) extra = strlen(title) + 2;
		len = extra + ni + na + 1;
		printf("\033%d,%d,%dm", pos, font, len);
		if (extra) printf("\005%s", title);
		fwrite(items, 1, ni, stdout);
		if (extra) putchar('\005');
		fwrite(actions, 1, na, stdout);
		putchar('\005');
	}
	ni = na = named = count = 0;
}

static void entry(item, action) char *item, *action;
{
	int len = strlen(action), raw;

	raw = len >= 2 && strcmp(action + len - 2, "\\c") == 0;
	if (raw) len -= 2;
	add(items, &ni, "\005", 1);
	if (*item == 0) item = " ";
	add(items, &ni, item, strlen(item));
	add(actions, &na, "\005", 1);
	add(actions, &na, action, len);
	if (*action && !raw) add(actions, &na, "\r", 1);
	count++;
}

int main(argc, argv) int argc; char **argv;
{
	static char line[512];
	char delim = '\t', *p, *q;
	int load = 1, sel = -1, pos, first = 1, i, gotname = 0;
	FILE *fp;

	ckmgrterm(argv[0]);
	for (i = 1; i < argc && argv[i][0] == '-'; i++) switch (argv[i][1]) {
	    case 'l': load = atoi(argv[i] + 2); break;
	    case 's': sel = atoi(argv[i] + 2); break;
	    case 'f': font = atoi(argv[i] + 2); break;
	    case 'd': delim = argv[i][2]; break;
	    case 'n': strncpy(title, argv[i] + 2, sizeof(title) - 1); gotname = 1; break;
	    default:
		fprintf(stderr, "Usage: menu [-lload] [-sselect] [-ffont] [-ddelim] [-nname] file...\n");
		return 1;
	}
	if (sel > 0) { printf("\033%dm", sel); return 0; }	/* only choose one that is loaded */
	if (i >= argc && isatty(0)) {
		fprintf(stderr, "Usage: menu [-lload] [-sselect] [-ffont] [-ddelim] [-nname] file...\n");
		return 1;
	}
	if (!gotname && i < argc) {		/* the name of the file, as a title */
		p = strrchr(argv[i], '/');
		strncpy(title, p ? p + 1 : argv[i], sizeof(title) - 1);
		if ((p = strrchr(title, '.')) != 0) *p = 0;
		for (p = title; *p; p++) if (*p >= 'a' && *p <= 'z') *p -= 'a' - 'A';
	}
	pos = load;
	do {
		fp = stdin;
		if (i < argc && (fp = fopen(argv[i], "r")) == NULL) { perror(argv[i]); return 1; }
		while (fgets(line, sizeof(line), fp) != NULL) {
			if ((p = strchr(line, '\n')) != 0) *p = 0;
			if (strncmp(line, "delim=", 6) == 0) { if (line[6]) delim = line[6]; continue; }
			if (strncmp(line, "font=", 5) == 0) { font = atoi(line + 5); continue; }
			if (strncmp(line, "pos=", 4) == 0) {
				if (!first) flush(pos);
				pos = atoi(line + 4);
				continue;
			}
			first = 0;
			if (strncmp(line, "name=", 5) == 0) {
				named = 1;
				if (line[5]) entry(line + 5, "");
				continue;
			}
			if ((p = strchr(line, delim)) == 0) p = "";
			else { *p++ = 0; while (*p == delim) p++; }
			if ((q = strchr(p, delim)) != 0) *q = 0;
			entry(line, p);
		}
		if (fp != stdin) fclose(fp);
	} while (++i < argc);
	flush(pos);
	if (sel != 0) printf("\033%dm", load);
	return 0;
}
