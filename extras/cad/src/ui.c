/* SPDX-License-Identifier: GPL-2.0-or-later
 * Copyright (C) 2026 Alvaro Alea
 *
 * ui.c - the dialogue: status line, command lines, menu, cursor, points,
 * selection of objects, scripts */
#include "cad.h"

int textscr;                    /* the text screen is shown */
int coords = 1;                 /* 0 only points, 1 always, 2 distance<angle */
int scripting, cancelled;
double lastpt[3], winp[4];
int wasx;                       /* the last window was a crossing one */
int osmode, aperture = 10, pickbox = 3;
char ibuf[HCOL + 32];
ENT **sel, **pickv;             /* what is selected; what a window finds */
int nsel, nprev;


/* ---- the text: the last lines, in a ring */
#define HN HROW
static char hist[HN][HCOL + 2];
static int hcur, hcol, hpage;

static char *hline(int back) { return hist[(hcur - back) & (HN - 1)]; }

static void cmdlines()
{
        s_text(0, CMDY, hline(1), COLS, 0);
        s_text(0, CMDY + chh, hline(0), COLS, 0);
}

/* row of the last line: the lowest, or tb over it. Without copies the screen is
 * written again only each half a screen */
static int tb;
static int lasty() { return textscr ? scrh - (tb + 1) * chh : CMDY + chh; }
static int hdrawn;              /* columns of the last line that are on the text screen */
static void tail()
{
        if (hcol > hdrawn) s_text(hdrawn * cw, lasty(), hline(0) + hdrawn, hcol - hdrawn, 0);
        hdrawn = hcol;
}

/* the text screen */
static void textall()
{
        int i;

        s_clear();
        for (i = 0; i < ROWS - tb; i++) s_text(0, scrh - (i + tb + 1) * chh, hline(i), slen(hline(i)), 0);
        hdrawn = hcol;
}

static void newline()
{
        if (textscr) {
                tail();
                if (hcol < COLS) s_text(hcol * cw, lasty(), "", 1, 0);       /* (the cursor) */
        }
        hcur = (hcur + 1) & (HN - 1);
        hist[hcur][0] = 0;
        hcol = hdrawn = 0;
        if (!textscr) return;
        if (tb) tb--;
        else if (!s_scroll(chh)) { tb = ROWS / 2; textall(); }
}

void u_puts(char *s)
{
        int nl = 0, hcol0 = hcol;               /* (only the new ones are drawn) */
        char *l;

        for (; *s; s++) {
                if (*s == '\n') { newline(); nl = 1; continue; }
                if (hcol >= COLS) { newline(); nl = 1; }
                l = hline(0);
                if (*s == '\t') { do l[hcol++] = ' '; while (hcol < 20); l[hcol] = 0; continue; }
                l[hcol++] = *s;
                l[hcol] = 0;
        }
        if (textscr) tail();
        else if (nl) cmdlines();
        else s_text(hcol0 * cw, CMDY + chh, hline(0) + hcol0, hcol - hcol0, 0);
}

static void back1()
{
        if (!hcol) return;
        hist[hcur][--hcol] = 0;
        if (hdrawn > hcol) hdrawn = hcol;
        s_text(hcol * cw, lasty(), " ", 1, 0);
}

static void curs(int on)        /* the text cursor */
{
        if (hcol < COLS) s_text(hcol * cw, lasty(), " ", 1, on);
}

void u_text()
{
        hpage = 0;
        if (textscr) return;
        s_save();
        tb = 0;
        textscr = 1;
        textall();
}

/* the menu of the beginning: only text, with the letter of the console */
int inmenu;
void u_fresh()
{
        int i;

        for (i = 0; i < HN; i++) hist[i][0] = 0;
        hcol = hdrawn = hpage = tb = 0;
        inmenu = textscr = 1;
        v_font(1);
        s_clear();
}

static void menuall();

void u_graph()
{
        if (!textscr) return;
        textscr = 0;
        if (!s_rest()) {                /* no copy: all again */
                v_frame();
                menuall();
                v_redraw();
        }
        cmdlines();
        u_status();
}

/* after each line of a long list */
void u_more()
{
        int k;

        if (!textscr || ++hpage < ROWS - 3 || scripting) return;
        hpage = 0;
        pr("\nPress RETURN to continue:");
        for (;;) {
                k = k_get() & 255;
                if (k == 3 || k == 27) { cancelled = 1; break; }
                if (k == 13 || k == 32 || mbut) break;
                k_idle();
        }
        mbut = 0;
}

/* ---- status line */
static void stcoord(char *s)
{
        int n = slen(s), x;

        if (n > 32) s[n = 32] = 0;
        x = MENX + 2 - 33 * cw;
        if (x < 44 * cw) x = scrw - 33 * cw;    /* (after Block) */
        s_text(x, 0, "", 33 - n, 0);
        s_text(x + (33 - n) * cw, 0, s, n, 0);
}

void u_status()
{
        char b[80];

        if (textscr) return;
        scpy(b, "Layer ", 10);
        scpy(b + 6, layer[clay].name, 20);
        s_text(0, 0, b, 27, 0);
        s_text(27 * cw, 0, ortho ? "Ortho" : "", 6, 0);
        s_text(33 * cw, 0, snap ? "Snap" : "", 5, 0);
        s_text(38 * cw, 0, inblk ? "Block" : "", 6, 0);
        fmtf(b, "%f,%f", (int *) lastpt);
        stcoord(b);
}

/* ---- the menu at the right. LABEL|what is typed; $PAGE another page */
static char *mpages[] = {
        "ROOT", "CAD|$ROOT", "* * * *|$OSNAP", "BLOCKS|$BLOCKS", "DIM:|$DIM", "DISPLAY|$DISPLAY",
        "DRAW|$DRAW", "EDIT|$EDIT", "INQUIRY|$INQUIRY", "LAYER:|$LAYER", "SETTINGS|$SETTINGS",
        "UTILITY|$UTILITY", "", "SAVE:|^C^CSAVE ", 0,
        "OSNAP", "CAD|$ROOT", "", "CENter|CEN ", "ENDpoint|END ", "INSert|INS ", "INTersec|INT ", "MIDpoint|MID ",
        "NEArest|NEA ", "NODe|NOD ", "PERpend|PER ", "QUAdrant|QUA ", "QUICK,|QUI,", "TANgent|TAN ",
        "NONE|NON ", "", "U:|^C^CU ", "REDO:|^C^CREDO ", "REDRAW:|'REDRAW ", 0,
        "BLOCKS", "CAD|$ROOT", "* * * *|$OSNAP", "ATTDEF:|^C^CATTDEF ", "ATTDISP:|^C^CATTDISP ",
        "ATTEDIT:|^C^CATTEDIT ", "ATTEXT:|^C^CATTEXT ", "BASE:|^C^CBASE ", "BLOCK:|^C^CBLOCK ", "INSERT:|^C^CINSERT ",
        "MINSERT:|^C^CMINSERT ", "WBLOCK:|^C^CWBLOCK ", "EXPLODE:|^C^CEXPLODE ", 0,
        "DIM", "CAD|$ROOT", "* * * *|$OSNAP", "DIM:|^C^CDIM ", "DIM1:|^C^CDIM1 ", "", "HORIZ|HOR ", "VERTICAL|VER ",
        "ALIGNED|ALI ", "ROTATED|ROT ", "BASELINE|BAS ", "CONTINUE|CON ", "RADIUS|RAD ", "DIAMETER|DIA ", "ANGULAR|ANG ",
        "CENTER|CEN ", "LEADER|LEA ", "HOMETEXT|HOM ", "NEWTEXT|NEW ", "UPDATE|UPD ", "STATUS|STA ", "EXIT|^C^C", 0,
        "DISPLAY", "CAD|$ROOT", "* * * *|$OSNAP", "FILL:|^C^CFILL ", "PAN:|'PAN ", "QTEXT:|^C^CQTEXT ", "REDRAW:|'REDRAW ",
        "REGEN:|^C^CREGEN ", "VIEW:|'VIEW ", "VPOINT:|^C^CVPOINT ", "PLAN:|^C^CPLAN ", "ZOOM:|'ZOOM ", "",
        " All|A ", " Extents|E ", " Previous|P ", " Window|W ", "", " ON|ON ", " OFF|OFF ", 0,
        "DRAW", "CAD|$ROOT", "* * * *|$OSNAP", "ARC:|^C^CARC ", "CIRCLE:|^C^CCIRCLE ", "DONUT:|^C^CDONUT ",
        "ELLIPSE:|^C^CELLIPSE ", "HATCH:|^C^CHATCH ", "LINE:|^C^CLINE ", "PLINE:|^C^CPLINE ", "POINT:|^C^CPOINT ",
        "POLYGON:|^C^CPOLYGON ", "SOLID:|^C^CSOLID ", "TEXT:|^C^CTEXT ", "TRACE:|^C^CTRACE ", "",
        " Arc|A ", " Center|C ", " Close|C ", " Diameter|D ", " End|E ", " Width|W ", " Undo|U ", "",
        "EDIT|$EDIT", 0,
        "EDIT", "CAD|$ROOT", "* * * *|$OSNAP", "ARRAY:|^C^CARRAY ", "BREAK:|^C^CBREAK ", "CHAMFER:|^C^CCHAMFER ",
        "CHANGE:|^C^CCHANGE ", "COPY:|^C^CCOPY ", "DIVIDE:|^C^CDIVIDE ", "ERASE:|^C^CERASE ", "EXPLODE:|^C^CEXPLODE ",
        "EXTEND:|^C^CEXTEND ", "FILLET:|^C^CFILLET ", "MIRROR:|^C^CMIRROR ", "MOVE:|^C^CMOVE ", "OFFSET:|^C^COFFSET ",
        "PEDIT:|^C^CPEDIT ", "ROTATE:|^C^CROTATE ", "SCALE:|^C^CSCALE ", "STRETCH:|^C^CSTRETCH ", "TRIM:|^C^CTRIM ",
        "UNDO:|^C^CUNDO ", "", "Window|W ", "Last|L ", "Previous|P ", "Crossing|C ", "DRAW|$DRAW", 0,
        "INQUIRY", "CAD|$ROOT", "* * * *|$OSNAP", "AREA:|^C^CAREA ", "DBLIST:|^C^CDBLIST ", "DIST:|^C^CDIST ", "HELP:|'HELP ",
        "ID:|^C^CID ", "LIST:|^C^CLIST ", "STATUS:|^C^CSTATUS ", 0,
        "LAYER", "CAD|$ROOT", "* * * *|$OSNAP", "LAYER:|^C^CLAYER ", "", "?|? ", "Make|M ", "Set|S ", "New|N ", "ON|ON ",
        "OFF|OFF ", "Color|C ", "Ltype|L ", "Freeze|F ", "Thaw|T ", "", "red|RED ", "yellow|YELLOW ", "green|GREEN ",
        "cyan|CYAN ", "blue|BLUE ", "magenta|MAGENTA ", "white|WHITE ", 0,
        "SETTINGS", "CAD|$ROOT", "* * * *|$OSNAP", "APERTUR:|^C^CAPERTURE ", "COLOR:|^C^CCOLOR ", "GRID:|^C^CGRID ",
        "LIMITS:|^C^CLIMITS ", "LINETYP:|^C^CLINETYPE ", "ORTHO:|^C^CORTHO ", "OSNAP:|^C^COSNAP ", "SETVAR:|'SETVAR ",
        "SNAP:|^C^CSNAP ", "STYLE:|^C^CSTYLE ", "UNITS:|^C^CUNITS ", "", " ON|ON ", " OFF|OFF ", 0,
        "UTILITY", "CAD|$ROOT", "* * * *|$OSNAP", "DXFIN:|^C^CDXFIN ", "DXFOUT:|^C^CDXFOUT ", "END:|^C^CEND ",
        "FILES:|^C^CFILES ", "NEW:|^C^CNEW ", "PLOT:|^C^CPLOT ", "QUIT:|^C^CQUIT ", "SAVE:|^C^CSAVE ", "SCRIPT:|^C^CSCRIPT ", "",
        " Yes|Y ", " No|N ", 0,
        0
};
static char **mpage;
static int mhot = -1;

static int mofs;                /* first one shown, if the page is too long */

/* what is in line i, 0 = nothing */
static char *mentry(int i)
{
        int n;

        for (n = 0; mpage[n]; n++) ;
        if (n > MENN) {
                if (i == MENN - 1) return "more...|$";
                i += mofs;
        }
        return i < n ? mpage[i] : (char *) 0;
}

static void mitem(int i, int att)
{
        char b[12], *p = mentry(i);
        int k;

        b[0] = 0;
        if (p) for (k = 0; p[k] && p[k] != '|' && k < MENW; k++) { b[k] = p[k]; b[k + 1] = 0; }
        s_text(MENX + 1, WY0 + 1 + i * chh, b, MENW, att);
}

static void menuall()
{
        int i;

        for (i = 0; i < MENN; i++) mitem(i, 0);
        mhot = -1;
}

void u_menu(char *page)
{
        char **p = mpages;
        int i;

        if (!*page) {                   /* more of the same */
                mofs += MENN - 1;
                for (i = 0; mpage[i]; i++) ;
                if (mofs >= i) mofs = 0;
        } else {
                mofs = 0;
                while (*p && scmp(*p, page)) {
                        while (*p) p++;
                        p++;
                }
                if (*p) mpage = p + 1;
        }
        menuall();
}

/* ---- keys: the ones of the menu, of a script, typed before */
static char mac[80], *macp = "";
static int pend[32], ph, pt_;
#define SCRMAX 3000
static char scbuf[SCRMAX + 2], *scp;

static char scname[FNLEN];              /* "" = the whole file has been read */
static long scoff;

/* the next piece of the script. The file is open only here: the commands use files */
static int script_more()
{
        char *p = scbuf;
        long n;
        int c = 0;

        scp = scbuf;
        *p = 0;
        if (!scname[0]) return 0;
        if (!f_open(scname)) { scname[0] = 0; return 0; }
        for (n = scoff; n && c >= 0; n--) c = f_getc();
        while (p < scbuf + SCRMAX) {
                if ((c = f_getc()) < 0 || c == 26) { scname[0] = 0; break; }
                scoff++;
                if (c != 13) *p++ = c;
        }
        f_close_r();
        *p = 0;
        return p > scbuf || !scname[0];
}

int script_open(char *name)
{
        scpy(scname, name, FNLEN);
        scoff = 0;
        if (!script_more()) return 0;
        scripting = 1;
        return 1;
}

/* while it works: ^C or ESC stop it; the others are kept */
int u_key()
{
        int k = k_get(), c = k & 255;

        if (!k) return cancelled;
        if (c == 3 || c == 27) { cancelled = 1; scripting = 0; ph = pt_ = 0; }
        else if (((ph + 1) & 31) != pt_) { pend[ph] = k; ph = (ph + 1) & 31; }
        return cancelled;
}

static int nextkey()
{
        int k;

        if (*macp) {
                k = *macp++;
                if (k == '^') k = *macp++ & 31;
                return k;
        }
        if (ph != pt_) { k = pend[pt_]; pt_ = (pt_ + 1) & 31; return k; }
        k = k_get();
        if (scripting) {
                if (k && ((k & 255) == 3 || (k & 255) == 27)) { scripting = 0; return 3; }
                if (*scp || (script_more() && *scp)) { k = *scp++; return k == '\n' ? 13 : k; }
                scripting = 0;
        }
        return k;
}

/* ---- the cursor on the screen: XOR, so the same call puts and takes it */
static int cshown, cx, cy, ctype;       /* 0 nothing, 1 cross, 2 box */
static int rshown, rtype;               /* rubber: 1 line, 2 rectangle */
static long rl[4];
static double rb[3];
static int boxsz;

static void boxx(int x, int y, int r)
{
        int x0 = x - r, x1 = x + r, y0 = y - r + (r > 5 ? 2 : 0), y1 = y + r - (r > 5 ? 2 : 0);

        if (x0 < WX0 || x1 > WX1 || y0 < WY0 || y1 > WY1) return;
        s_xline(x0, y0, x1, y0);
        s_xline(x0, y1, x1, y1);
        s_xline(x0, y0 + 1, x0, y1 - 1);
        s_xline(x1, y0 + 1, x1, y1 - 1);
}

static void cxor()
{
        if (ctype & 1) s_cross(cx, cy);
        if (ctype & 2) boxx(cx, cy, boxsz);
}

static void rxor()
{
        long p[4];
        int k;

        vwin[0] = WX0; vwin[1] = WY0; vwin[2] = WX1; vwin[3] = WY1;
        for (k = 0; k < (rtype == 2 ? 4 : 1); k++) {
                p[0] = k == 1 ? rl[2] : rl[0]; p[1] = k == 2 ? rl[3] : rl[1];
                p[2] = k == 3 ? rl[0] : rl[2]; p[3] = k == 0 && rtype == 2 ? rl[1] : rl[3];
                if (rtype == 2 && k == 0) p[3] = rl[1];
                if (v_clip(p) >= 0) s_xline((int) p[0], (int) p[1], (int) p[2], (int) p[3]);
        }
}

static void hidecur()
{
        if (rshown) { rxor(); rshown = 0; }
        if (cshown) { cxor(); cshown = 0; }
}

static void clampw(int *x, int *y)
{
        if (*x > WX1) *x = WX1;
        if (*y < WY0) *y = WY0;
        if (*y > WY1) *y = WY1;
}

/* point under the cursor, with snap and ortho */
static void curpt(double *p, double *base, int flags)
{
        int x = mx, y = my;
        double dx, dy;

        clampw(&x, &y);
        v_unproj(x, y, p);
        if (snap && snapsp[0] > 0.0 && snapsp[1] > 0.0) {
                p[0] = floor(p[0] / snapsp[0] + 0.5) * snapsp[0];
                p[1] = floor(p[1] / snapsp[1] + 0.5) * snapsp[1];
        }
        if (ortho && base && !(flags & (I_RECT | I_NOORT))) {
                dx = fabs(p[0] - base[0]); dy = fabs(p[1] - base[1]);
                if (dx > dy) p[1] = base[1]; else p[0] = base[0];
        }
}

static void showcur(double *base, int flags, int type, int slow)
{
        long q[2];
        double p[3];
        char b[60];
        int x = mx, y = my;

        clampw(&x, &y);
        cx = x; cy = y; ctype = type;
        curpt(p, base, flags);
        if (snap && type == 1) {                /* the cross goes from point to point */
                v_wpt(p, q);
                if (q[0] >= WX0 && q[0] <= WX1 && q[1] >= WY0 && q[1] <= WY1) { cx = (int) q[0]; cy = (int) q[1]; }
        }
        if (type) { cxor(); cshown = 1; }
        if (base && !(flags & I_NORUB)) {
                rtype = flags & I_RECT ? 2 : 1;
                v_wpt(base, rl);
                v_wpt(p, rl + 2);
                rxor();
                rshown = 1;
        }
        if (slow && coords) {
                if (coords == 2 && base && !(flags & I_RECT)) {
                        double v[2];
                        v[0] = hyp(p[0] - base[0], p[1] - base[1]);
                        v[1] = ang(p[0] - base[0], p[1] - base[1]);
                        fmtf(b, "%f<%a", (int *) v);
                } else fmtf(b, "%f,%f", (int *) p);
                stcoord(b);
        }
}

void blip(double *p)
{
        long q[2];
        int x, y;

        if (!blips) return;
        v_wpt(p, q);
        if (q[0] < WX0 + 3 || q[0] > WX1 - 3 || q[1] < WY0 + 3 || q[1] > WY1 - 3) return;
        x = (int) q[0]; y = (int) q[1];
        s_xline(x - 3, y, x + 3, y);
        s_xline(x, y - 2, x, y - 1);
        s_xline(x, y + 1, x, y + 2);
}

void prompt_(char *s) { u_puts(s); hpage = 0; }

static int osov;                /* object snap for the next point only */
static int curtype = 1;         /* cursor of this prompt */
int inapos;

static void toggle(int *v, char *n)
{
        *v = !*v;
        pr(*v ? "<%s on>" : "<%s off>", n);
        u_status();
}

/* the window has another size, or something was over it */
int winch;
static void newsize()
{
        winch = cshown = rshown = tb = 0;
        v_size();
        if (mx >= scrw) mx = scrw - 1;
        if (my >= scrh) my = scrh - 1;
        if (textscr) { textall(); return; }
        v_frame();
        menuall();
        v_redraw();
        cmdlines();
        u_status();
}

/* the heart of it: asks prompt, and waits for text (ENTER or blank) or a point.
 * Text goes to ibuf. base: start of the rubber line */
int getln(char *prompt, int flags, double *base, double *pt)
{
        int n = 0, k, c, ox = -1, oy = -1, kbp = 0, hot, type, still = 0;
        double t[3];

        if (cancelled) return G_CAN;
        if (pt) u_graph();
        prompt_(prompt);
        ibuf[0] = 0;
        mbut = 0;
        for (;;) {
                if (winch) { newsize(); ox = -1; }
                k = nextkey();
                if (!k && mbut) {
                        c = mbut;
                        mbut = 0;
                        if (textscr) continue;
                        hidecur();
                        ox = -1;
                        if (c & 2) k = 13;
                        else if (mx > WX1) {
                                char *p;
                                int i = (my - WY0 - 1) / chh;
                                if (my <= WY0 || i >= MENN) continue;
                                p = mentry(i);
                                if (!p) continue;
                                for (macp = p; *macp && *macp != '|'; macp++) ;
                                if (!*macp) continue;
                                scpy(mac, macp + 1, 80);
                                macp = "";
                                if (mac[0] == '$') u_menu(mac + 1);
                                else macp = mac;
                                continue;
                        } else {
                                if (!pt || flags & I_NOPT) continue;
pick:                           hidecur();
                                curpt(t, base, flags);
                                c = osov ? osov : curtype == 1 ? osmode : 0;
                                if (c && !(c & OS_NON)) {
                                        int x = mx, y = my;
                                        clampw(&x, &y);
                                        if (osnap(c, t, base, x, y) == 0 && osov) {
                                                osov = 0;
                                                pr("\nNo object found for specified object snap.\n");
                                                prompt_(prompt);
                                                n = 0;
                                                ibuf[0] = 0;
                                                kbp = 0;
                                                continue;
                                        }
                                }
                                osov = 0;
                                pt[0] = t[0]; pt[1] = t[1]; pt[2] = t[2];
                                return G_PT;
                        }
                }
                if (!k) {                       /* nothing: the cursor */
                        if (textscr) { k_idle(); continue; }
                        if (mx != ox || my != oy) {
                                hidecur();
                                ox = mx; oy = my;
                                still = 0;
                                hot = mx > WX1 && my > WY0 ? (my - WY0 - 1) / chh : -1;
                                if (hot != mhot) {
                                        if (mhot >= 0 && mhot < MENN) mitem(mhot, 0);
                                        if (hot >= 0 && hot < MENN) mitem(hot, 1);
                                        mhot = hot;
                                }
                                if (hot < 0) {
                                        type = curtype;
                                        boxsz = pickbox;
                                        if (type == 1 && (osov || osmode) && pt) { type = 3; boxsz = aperture; }
                                        showcur(pt ? base : 0, flags, type, 0);
                                }
                                curs(1);
                        } else if (still == 1 && !(mx > WX1 && my > WY0)) {
                                hidecur();      /* it has stopped: the coordinates */
                                type = curtype;
                                if (type == 1 && (osov || osmode) && pt) type = 3;
                                showcur(pt ? base : 0, flags, type, 1);
                                still = 2;
                        }
                        if (!still) still = 1;
                        k_idle();
                        continue;
                }
                c = k & 255;
                if (c == 20) { c = 0; k = 0x3B00; }     /* ^T is F1 */
                if (!c) {
                        c = k >> 8 & 255;
                        switch (c) {
                        case 0x3B: if (inmenu) continue; hidecur(); ox = -1; if (textscr) u_graph(); else u_text(); continue;
                        case 0x3C: coords = coords == 2 ? 0 : coords + 1;
                                pr(coords ? "<Coords on>" : "<Coords off>"); continue;
                        case 0x3D: hidecur(); ox = -1; toggle(&grid, "Grid"); v_redraw(); continue;
                        case 0x3E: toggle(&ortho, "Ortho"); ox = -1; continue;
                        case 0x3F: toggle(&snap, "Snap"); ox = -1; continue;
                        case 0x4B: case 0x4D: case 0x48: case 0x50:
                                k = k_shift();
                                if (c == 0x4B && (n || k & 4)) { c = 8; break; }
                                k = k & 2 ? 16 : 2;
                                if (c == 0x4B) mx -= k; else if (c == 0x4D) mx += k;
                                else if (c == 0x48) my -= k; else my += k;
                                if (mx < 0) mx = 0;
                                if (mx >= scrw) mx = scrw - 1;
                                if (my < WY0) my = WY0;
                                if (my > WY1) my = WY1;
                                kbp = 1;
                                continue;
                        default: continue;
                        }
                }
                if (c == 13 || c == 10 || (c == ' ' && !(flags & I_STR) && n < COLS)) {
                        if (!n && kbp && c != ' ') {            /* cursor keys and ENTER */
                                if (mx > WX1) { mbut = 1; kbp = 0; continue; }
                                if (pt && !(flags & I_NOPT)) goto pick;
                        }
                        hidecur();
                        curs(0);
                        if (!(flags & I_STR) && ibuf[0] == '\'' && ibuf[1]) {
                                char b[20];
                                int s = curtype, o = osov;
                                scpy(b, ibuf + 1, 20);
                                upper(b);
                                curtype = 1;
                                if (inapos) pr("\n** Already in a transparent command **");
                                else {
                                        inapos = 1;
                                        docmd(b);
                                        inapos = 0;
                                }
                                cancelled = 0;
                                curtype = s; osov = o;
                                pr("\nResuming command.\n");
                                prompt_(prompt);
                                n = 0; ibuf[0] = 0; ox = -1;
                                continue;
                        }
                        return n ? G_STR : G_NUL;
                }
                switch (c) {
                case 3: case 27:
                        hidecur();
                        curs(0);
                        cancelled = 1;
                        osov = 0;
                        curtype = 1;
                        if (!*macp) pr("*Cancel*");
                        return G_CAN;
                case 8: case 127:
                        if (n) { curs(0); ibuf[--n] = 0; back1(); curs(1); }
                        continue;
                case 24: curs(0); while (n) { n--; back1(); } ibuf[0] = 0; curs(1); continue;
                case 2: toggle(&snap, "Snap"); ox = -1; continue;
                case 15: toggle(&ortho, "Ortho"); ox = -1; continue;
                case 7: hidecur(); ox = -1; toggle(&grid, "Grid"); v_redraw(); continue;
                case 4: coords = coords == 2 ? 0 : coords + 1; continue;
                }
                if (c >= ' ' && c < 127 && n < COLS + 28) {
                        char b[2];
                        ibuf[n++] = c; ibuf[n] = 0;
                        b[0] = c; b[1] = 0;
                        u_puts(b);
                        curs(1);
                }
        }
}

/* ---- text to point: x,y  @x,y  @d<a  d<a  @ */
int parsept(char *s, double *pt)
{
        int rel = 0;
        double a, b;

        if (*s == '@') {
                rel = 1;
                if (!*++s) { pt[0] = lastpt[0]; pt[1] = lastpt[1]; pt[2] = 0.0; return 1; }
        }
        if (!(*s == '-' || *s == '+' || *s == '.' || (*s >= '0' && *s <= '9'))) return 0;
        a = str2d(&s);
        if (*s == ',') {
                s++;
                if (!(*s == '-' || *s == '+' || *s == '.' || (*s >= '0' && *s <= '9'))) return 0;
                b = str2d(&s);
                if (*s == ',') { s++; str2d(&s); }      /* (z: not used) */
        } else if (*s == '<') {
                s++;
                b = RAD(str2d(&s));
                pt[0] = b;
                b = a * sin(pt[0]);
                a = a * cos(pt[0]);
        } else return 0;
        if (*s) return 0;
        pt[0] = rel ? lastpt[0] + a : a;
        pt[1] = rel ? lastpt[1] + b : b;
        pt[2] = 0.0;
        return 1;
}

static char *osn[12] = { "ENDpoint", "MIDpoint", "CENter", "NODe", "QUAdrant", "INTersec", "INSert",
        "PERpend", "TANgent", "NEArest", "QUIck", "NONe" };

/* END,INT ... -> bits, 0 = it is something else */
int oswords(char *s)
{
        int m = 0, i, n;

        while (*s) {
                for (n = 0; s[n] && s[n] != ','; n++) ;
                if (n < 3) return 0;
                for (i = 0; i < 12; i++) if (!sncmpi(s, osn[i], n)) break;
                if (i == 12) return 0;
                m |= 1 << i;
                s += n;
                if (*s) s++;
        }
        return m;
}

static int ptflags;
int getpt(char *prompt, double *base, double *pt)
{
        int r, f = ptflags;
        char *p = prompt;

        ptflags = 0;
        for (;;) {
                r = getln(p, f, base, pt);
                if (r == G_STR) {
                        if (parsept(ibuf, pt)) {
                                r = G_PT;
                                if (osov) {             /* END and then coordinates */
                                        long q[2];
                                        v_wpt(pt, q);
                                        if (!(osov & OS_NON) && (q[0] < WX0 || q[0] > WX1 || q[1] < WY0 || q[1] > WY1
                                            || !osnap(osov, pt, base, (int) q[0], (int) q[1]))) {
                                                osov = 0;
                                                pr("\nNo object found for specified object snap.");
                                                p = prompt;
                                                continue;
                                        }
                                        osov = 0;
                                }
                        } else if ((osov = oswords(ibuf)) != 0) { p = " of "; continue; }
                }
                if (r == G_PT) {
                        lastpt[0] = pt[0]; lastpt[1] = pt[1];
                        blip(pt);
                }
                return r;
        }
}

int getrect(char *prompt, double *base, double *pt)
{
        ptflags = I_RECT;
        return getpt(prompt, base, pt);
}

int kw(char *words)
{
        char *w = words, caps[16], word[24];
        int i = 1, n, c, l = slen(ibuf);

        while (*w) {
                for (n = c = 0; *w && *w != ' '; w++) {
                        if (n < 23) word[n++] = *w;
                        if ((*w < 'a' || *w > 'z') && c < 15) caps[c++] = *w;
                }
                word[n] = caps[c] = 0;
                if (!scmpi(ibuf, caps) || (l >= c && l <= n && !sncmpi(ibuf, word, l))) return i;
                while (*w == ' ') w++;
                i++;
        }
        return 0;
}

/* number of the word, 0 = only ENTER */
int getkw(char *prompt, char *words)
{
        int r;

        for (;;) {
                r = getln(prompt, 0, (double *) 0, (double *) 0);
                if (r != G_STR) return r;
                if ((r = kw(words)) != 0) return r;
                pr("\nInvalid option keyword.");
        }
}

int getstr(char *prompt, char *b, int max)
{
        int r = getln(prompt, 0, (double *) 0, (double *) 0);

        if (r == G_STR) scpy(b, ibuf, max);
        return r;
}

int getnum(char *prompt, double *v)
{
        int r;
        char *p;

        for (;;) {
                r = getln(prompt, 0, (double *) 0, (double *) 0);
                if (r != G_STR) return r;
                if (!isnum(ibuf)) { pr("\nRequires numeric value."); continue; }
                p = ibuf;
                *v = str2d(&p);
                return G_PT;
        }
}

int getint(char *prompt, int *v)
{
        double d;
        int r = getnum(prompt, &d);

        if (r == G_PT) *v = (int) (long) d;
        return r;
}

/* a number, or the distance from base (or between two points) */
int getdist(char *prompt, double *base, double *v)
{
        double a[3], b[3];
        int r = getln(prompt, 0, base, a);
        char *p = ibuf;

        if (r == G_STR) {
                if (isnum(ibuf)) { *v = str2d(&p); return G_PT; }
                if (!parsept(ibuf, a)) return r;
                r = G_PT;
        }
        if (r != G_PT) return r;
        blip(a);
        if (!base) {
                b[0] = a[0]; b[1] = a[1]; b[2] = a[2];
                r = getpt("  Second point: ", b, a);
                if (r != G_PT) return r;
                base = b;
        }
        *v = hyp(a[0] - base[0], a[1] - base[1]);
        return G_PT;
}

int getang(char *prompt, double *base, double *v)
{
        double a[3], b[3];
        int r = getln(prompt, 0, base, a);
        char *p = ibuf;

        if (r == G_STR) {
                if (*p == '<') p++;
                if (isnum(p)) { *v = str2d(&p); return G_PT; }
                if (!parsept(ibuf, a)) return r;
                r = G_PT;
        }
        if (r != G_PT) return r;
        blip(a);
        if (!base) {
                b[0] = a[0]; b[1] = a[1]; b[2] = a[2];
                r = getpt("  Second point: ", b, a);
                if (r != G_PT) return r;
                base = b;
        }
        *v = ang(a[0] - base[0], a[1] - base[1]);
        return G_PT;
}

static int sfull;                       /* it has been said that there is no room */
/* ---- objects */
static void addsel(ENT *e, int rem, int *found)
{
        int i;

        if (rem) {
                if (!(e->fl & F_SEL)) return;
                e->fl &= ~F_SEL;
                for (i = 0; i < nsel; i++) if (sel[i] == e) break;
                for (nsel--; i < nsel; i++) sel[i] = sel[i + 1];
                v_hilite(e, 0);
                (*found)++;
                return;
        }
        (*found)++;
        if (e->fl & F_SEL) return;
        if (nsel >= MAXSEL) { if (!sfull++) pr("\n** Only %d objects can be selected **", MAXSEL); return; }
        e->fl |= F_SEL;
        sel[nsel++] = e;
        v_hilite(e, 1);
}

void sel_off()
{
        int i, k;

        for (i = k = 0; i < nsel; i++) {
                if (sel[i]->fl & F_SEL) {
                        sel[i]->fl &= ~F_SEL;
                        if (vis(sel[i])) v_hilite(sel[i], 0);
                }
                if (vis(sel[i])) sel[k++] = sel[i];
        }
        nprev = k;
        nsel = 0;
}

static void boxsel(ENT **t, double *a, double *b, int cross, int rem)
{
        long p[2], q[2];
        int n, i, f = 0;

        v_wpt(a, p); v_wpt(b, q);
        for (i = 0; i < 2; i++) {               /* (they are on the screen, or near) */
                if (p[i] < -30000) p[i] = -30000;
                if (p[i] > 30000) p[i] = 30000;
                if (q[i] < -30000) q[i] = -30000;
                if (q[i] > 30000) q[i] = 30000;
        }
        for (i = 0; i < 4; i++) winp[i] = i < 2 ? dmin(a[i], b[i]) : dmax(a[i - 2], b[i - 2]);
        wasx = cross;
        n = v_pick((int) p[0], (int) p[1], (int) q[0], (int) q[1], cross ? VM_HIT : VM_WIN, t, maxpick);
        if (n == maxpick) pr("\n** Only the first %d are taken: use smaller windows **", n);
        for (i = 0; i < n; i++) addsel(t[i], rem, &f);
        pr("  %d found.", f);
}

/* Select objects: the number of them, in sel; -1 cancel */
int select_(ENT ***list)
{
        ENT **t = pickv;
        double a[3], b[3];
        int r, rem = 0, k, f, np = nprev, box, first_ = 1;
        long q[2];
        ENT *e;

        if (list) *list = sel;
        nsel = nprev = sfull = 0;
        for (;;) {
                curtype = 2;
                r = getln(rem ? "\nRemove objects: " : "\nSelect objects: ", 0, (double *) 0, a);
                curtype = 1;
                if (r == G_CAN) return -1;
                if (r == G_NUL) break;
                f = 0;
                box = 0;
                if (r == G_STR) {
                        if (parsept(ibuf, a)) r = G_PT;
                        else {
                                k = kw("Window Crossing Last Previous Add Remove BOX AUto Undo ALL Multiple SIngle");
                                switch (k) {
                                case 1: case 2: box = k; break;
                                case 3:
                                        for (e = first(), sel[MAXSEL - 1] = 0; e; e = more(e)) sel[MAXSEL - 1] = e;
                                        if ((e = sel[MAXSEL - 1]) != 0) addsel(e, rem, &f);
                                        pr(" %d found.", f);
                                        break;
                                case 4:         /* (they are still in the first places of sel) */
                                        if (!np || !first_) { pr("\nNo previous selection set."); break; }
                                        for (k = 0; k < np; k++) if (vis(sel[k])) addsel(sel[k], rem, &f);
                                        pr(" %d found.", f);
                                        break;
                                case 5: rem = 0; break;
                                case 6: rem = 1; break;
                                case 7: case 8: box = 3; break;
                                case 9: if (nsel) addsel(sel[nsel - 1], 1, &f); break;
                                case 10: EACH(e) addsel(e, rem, &f); pr(" %d found.", f); break;
                                case 11: case 12: break;
                                default:
                                        pr("\n*Invalid selection*\nExpects a point or Window/Last/Crossing/BOX/ALL/Add/Remove/Previous/Undo");
                                }
                                if (!box) { if (nsel) first_ = 0; continue; }
                                if (getpt(box == 3 ? "\nFirst corner: " : "\nFirst corner: ", (double *) 0, a) != G_PT) {
                                        if (cancelled) return -1;
                                        continue;
                                }
                                if (getrect("  Other corner: ", a, b) != G_PT) {
                                        if (cancelled) return -1;
                                        continue;
                                }
                                if (box == 3) box = b[0] < a[0] ? 2 : 1;
                                boxsel(t, a, b, box == 2, rem);
                                if (nsel) first_ = 0;
                                continue;
                        }
                }
                v_wpt(a, q);
                if (q[0] < WX0 || q[0] > WX1 || q[1] < WY0 || q[1] > WY1) k = 0;
                else k = v_pick((int) q[0] - pickbox, (int) q[1] - pickbox, (int) q[0] + pickbox, (int) q[1] + pickbox,
                        VM_HIT, t, maxpick);
                if (k) addsel(t[k - 1], rem, &f);
                pr("  1 selected, %d found.", f);
                if (nsel) first_ = 0;
        }
        return nsel;
}

/* one entity, and where it was pointed at. 0 = ENTER (ibuf empty), a word or cancel */
ENT *pickone(char *prompt, double *pt)
{
        static ENT *t[200];
        long q[2];
        int r, k;

        for (;;) {
                curtype = 2;
                r = getln(prompt, 0, (double *) 0, pt);
                curtype = 1;
                if (r == G_STR && parsept(ibuf, pt)) r = G_PT;
                if (r == G_STR && !scmpi(ibuf, "L")) {
                        ENT *e, *l = 0;
                        EACH(e) l = e;
                        if (l) { pt[0] = D(l)[0]; pt[1] = D(l)[1]; return l; }
                }
                if (r != G_PT) return 0;
                lastpt[0] = pt[0]; lastpt[1] = pt[1];
                blip(pt);
                v_wpt(pt, q);
                k = v_pick((int) q[0] - pickbox, (int) q[1] - pickbox, (int) q[0] + pickbox, (int) q[1] + pickbox,
                        VM_HIT, t, 200);
                if (k) return t[k - 1];
                pr(*prompt == '\n' ? "\nNo entity found at that point." : "\nNo entity found at that point.\n");
                ibuf[0] = 0;
        }
}

void u_init()
{
        inmenu = 0;
        v_font(0);
        mpage = mpages + 1;
        mx = WCX; my = WCY;
        v_frame();
        u_menu("ROOT");
        cmdlines();
        u_status();
}
