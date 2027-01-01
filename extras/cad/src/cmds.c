/* SPDX-License-Identifier: GPL-2.0-or-later
 * Copyright (C) 2026 Alvaro Alea
 *
 * cmds.c - view, settings, inquiry and files; the table of commands; the main menu */
#include "cad.h"

char dwgname[FNLEN];
int quitting;
int luprec = 4, auprec;

/* ---- view */
static double zst[10][3];       /* ZOOM P */
static int nzst;

static void zpush()
{
        int i;

        if (nzst == 10) {
                for (i = 0; i < 9; i++) bcopy_((char *) zst[i], (char *) zst[i + 1], 24L);
                nzst = 9;
        }
        zst[nzst][0] = vcx; zst[nzst][1] = vcy; zst[nzst++][2] = vsc;
}

/* this box, all of it */
static void zbox(double x0, double y0, double x1, double y1)
{
        double w = x1 - x0, h = y1 - y0, a, b;

        vcx = (x0 + x1) / 2.0; vcy = (y0 + y1) / 2.0;
        if (w <= 0.0 && h <= 0.0) { w = h = 1.0; }
        a = w > 0.0 ? (WX1 - WX0 - 4) / w : 1e30;     /* (a line at the edge can be picked) */
        b = h > 0.0 ? (WY1 - WY0 - 4) / (h * ASP) : 1e30;
        vsc = dmin(a, b);
        if (vsc > 1e7) vsc = 1e7;
}

static double ebox[4];          /* the last extents */
static void zoomall(int ext)
{
        double b[4];
        int k = v_ext(b);

        if (!k) {
                if (cancelled) return;
                if (plan) for (k = 0; k < 4; k++) b[k] = lim[k];
                else { b[0] = b[1] = -1.0; b[2] = b[3] = 1.0; }
        } else if (!ext && plan) {
                b[0] = dmin(b[0], lim[0]); b[1] = dmin(b[1], lim[1]);
                b[2] = dmax(b[2], lim[2]); b[3] = dmax(b[3], lim[3]);
        }
        for (k = 0; k < 4; k++) ebox[k] = b[k];
        zbox(b[0], b[1], b[2], b[3]);
        vsc *= 0.99;
}

/* point of the screen in the plane of the view, where vcx, vcy are */
static void topl(double *p, double *q)
{
        q[0] = p[0] * vax[0] + p[1] * vax[1];
        q[1] = p[0] * vay[0] + p[1] * vay[1];
}

void c_zoom()
{
        double p[3], q[3], a[2], b[2], h, o[3];
        int k = getpt("All/Center/Extents/Previous/Window/<Scale(X)>: ", (double *) 0, p);
        char *s = ibuf;

        o[0] = vcx; o[1] = vcy; o[2] = vsc;
        if (k == G_CAN || k == G_NUL) return;
        if (k == G_STR) {
                if ((ibuf[0] >= '0' && ibuf[0] <= '9') || ibuf[0] == '.') {
                        h = str2d(&s);
                        if (h <= 0.0) return;
                        zpush();
                        if (*s == 'x' || *s == 'X') vsc *= h;
                        else {
                                zbox(lim[0], lim[1], lim[2], lim[3]);
                                vsc *= h;
                                vcx = o[0]; vcy = o[1];
                        }
                        v_regen();
                        return;
                }
                switch (kw("All Center Extents Previous Window")) {
                case 1: zpush(); zoomall(0); break;
                case 2:
                        if (getpt("\nCenter point: ", (double *) 0, p) != G_PT) return;
                        h = (WY1 - WY0) / (vsc * ASP);
                        pr("\nMagnification or Height <%f>: ", h);
                        k = getln("", 0, (double *) 0, (double *) 0);
                        if (k == G_CAN) return;
                        zpush();
                        if (k == G_STR) {
                                h = str2d(&s);
                                if (h <= 0.0) { nzst--; return; }
                                if (*s == 'x' || *s == 'X') vsc *= h;
                                else vsc = (WY1 - WY0) / (h * ASP);
                        }
                        topl(p, a);
                        vcx = a[0]; vcy = a[1];
                        break;
                case 3: zpush(); zoomall(1); break;
                case 4:
                        if (!nzst) { pr("\nNo previous view saved."); return; }
                        nzst--;
                        vcx = zst[nzst][0]; vcy = zst[nzst][1]; vsc = zst[nzst][2];
                        break;
                case 5:
                        if (getpt("\nFirst corner: ", (double *) 0, p) != G_PT) return;
                        goto win;
                default: pr("\nRequires a scale, two points, or option keyword."); return;
                }
        } else {
win:            if (getrect("  Other corner: ", p, q) != G_PT) return;
                topl(p, a); topl(q, b);
                if (a[0] == b[0] || a[1] == b[1]) return;
                zpush();
                zbox(dmin(a[0], b[0]), dmin(a[1], b[1]), dmax(a[0], b[0]), dmax(a[1], b[1]));
        }
        if (cancelled) { vcx = o[0]; vcy = o[1]; vsc = o[2]; nzst--; return; }
        v_regen();
}

void c_pan()
{
        double p[3], q[3], a[2], b[2];
        int k;

        if (getpt("Displacement: ", (double *) 0, p) != G_PT) return;
        k = getpt("  Second point: ", p, q);
        if (k == G_CAN || k == G_STR) return;
        if (k == G_NUL) { q[0] = p[0]; q[1] = p[1]; p[0] = p[1] = 0.0; }
        topl(p, a); topl(q, b);
        zpush();
        vcx -= b[0] - a[0]; vcy -= b[1] - a[1];
        v_regen();
}

void c_redraw() { u_graph(); v_redraw(); }
void c_regen() { u_graph(); pr("Regenerating drawing."); v_regen(); }

void c_view()
{
        char n[16];
        int i, k;
        VIEW *v;

        k = getkw("?/Delete/Restore/Save: ", "? Delete Restore Save");
        if (k < 1) return;
        if (k == 1) {
                u_text();
                pr("\nSaved views:");
                for (i = 0; i < nview; i++) { pr("\n  %s", view[i].name); u_more(); }
                return;
        }
        if (getstr("\nView name: ", n, 16) != G_STR) return;
        upper(n);
        for (i = 0; i < nview; i++) if (!scmp(view[i].name, n)) break;
        if (k == 4) {
                if (i == nview) {
                        if (nview == MAXVIEW - 1) { pr("\nToo many views."); return; }
                        nview++;
                }
                v = &view[i];
                scpy(v->name, n, 16);
                v->x = vcx; v->y = vcy; v->h = (WY1 - WY0) / (vsc * ASP);
                for (k = 0; k < 3; k++) v->dir[k] = vdir[k];
                modified = 1;
                return;
        }
        if (i == nview) { pr("\nCannot find view %s.", n); return; }
        if (k == 2) { for (nview--; i < nview; i++) view[i] = view[i + 1]; return; }
        v = &view[i];
        zpush();
        v_dir(v->dir[0], v->dir[1], v->dir[2]);
        vcx = v->x; vcy = v->y; vsc = (WY1 - WY0) / (v->h * ASP);
        u_graph();
        v_regen();
}

void c_vpoint()
{
        double d[3];
        char *s;
        int k, i;

        d[0] = d[1] = 0.0; d[2] = 1.0;
        pr("Enter view point <%f,", vdir[0]);
        pr("%f,", vdir[1]);
        pr("%f>: ", vdir[2]);
        k = getln("", 0, (double *) 0, (double *) 0);
        if (k != G_STR) return;
        for (s = ibuf, i = 0; i < 3 && *s; i++) { d[i] = str2d(&s); if (*s != ',') break; s++; }
        if (*s) { pr("\nInvalid point."); return; }
        v_dir(d[0], d[1], d[2]);
        nzst = 0;
        u_graph();
        pr("\nRegenerating drawing.");
        zoomall(1);
        v_regen();
}

void c_plan()
{
        v_dir(0.0, 0.0, 1.0);
        nzst = 0;
        u_graph();
        zoomall(1);
        v_regen();
}

/* ---- settings */
static void onoff(char *n, int *v, int regen)
{
        int k;

        pr("ON/OFF <%s>: ", *v ? "On" : "Off");
        k = getkw("", "ON OFF");
        if (k < 1) return;
        *v = k == 1;
        u_status();
        if (regen) pr("\nThe next REGEN shows it.");
}
void c_ortho() { onoff("ORTHO", &ortho, 0); }
void c_fill() { onoff("FILL", &fill, 1); }
void c_qtext() { onoff("QTEXT", &qtext, 1); }
void c_blipmode() { onoff("BLIPMODE", &blips, 0); }

static void spacing(char *q, double *sp, int *on)
{
        int k;
        double v = sp[0];

        pr(q, v);
        k = getln("", 0, (double *) 0, (double *) 0);
        if (k == G_CAN) return;
        if (k == G_STR) {
                if (isnum(ibuf)) {
                        char *s = ibuf;
                        v = str2d(&s);
                        if (v < 0.0) return;
                        sp[0] = sp[1] = v;
                } else switch (kw("ON OFF Aspect Snap")) {
                        case 1: break;
                        case 2: *on = 0; goto out;
                        case 3:
                                pr("\nHorizontal spacing <%f>: ", sp[0]);
                                if (getdist("", (double *) 0, &sp[0]) == G_CAN) return;
                                pr("\nVertical spacing <%f>: ", sp[1]);
                                if (getdist("", (double *) 0, &sp[1]) == G_CAN) return;
                                break;
                        case 4: sp[0] = snapsp[0]; sp[1] = snapsp[1]; break;
                        default: pr("\nInvalid."); return;
                }
        }
        *on = 1;
out:    u_status();
}
void c_snap() { spacing("Snap spacing or ON/OFF/Aspect <%f>: ", snapsp, &snap); }
void c_grid()
{
        spacing("Grid spacing or ON/OFF/Snap/Aspect <%f>: ", gridsp, &grid);
        u_graph();
        v_redraw();
}

void c_osnap()
{
        int k = getln("Object snap modes: ", 0, (double *) 0, (double *) 0);

        if (k == G_CAN) return;
        if (k == G_NUL) { osmode = 0; return; }
        if (!(k = oswords(ibuf))) { pr("\nInvalid object snap mode."); return; }
        osmode = k & OS_NON ? 0 : k;
}

void c_aperture()
{
        int v = aperture / 2;

        pr("Object snap target height (1-50 pixels) <%d>: ", v);
        if (getint("", &v) != G_PT || v < 1 || v > 50) return;
        aperture = v * 2;
}

void c_limits()
{
        double p[3], q[3];
        int k;

        pr("ON/OFF/<Lower left corner> <%f,", lim[0]);
        pr("%f>: ", lim[1]);
        k = getpt("", (double *) 0, p);
        if (k == G_CAN || k == G_STR) return;
        if (k == G_NUL) { p[0] = lim[0]; p[1] = lim[1]; }
        pr("\nUpper right corner <%f,", lim[2]);
        pr("%f>: ", lim[3]);
        k = getrect("", p, q);
        if (k == G_CAN || k == G_STR) return;
        if (k == G_NUL) { q[0] = lim[2]; q[1] = lim[3]; }
        if (q[0] <= p[0] || q[1] <= p[1]) { pr("\nInvalid limits"); return; }
        lim[0] = p[0]; lim[1] = p[1]; lim[2] = q[0]; lim[3] = q[1];
        modified = 1;
}

void c_base()
{
        double p[3];

        pr("Base point <%f,", insbase[0]);
        pr("%f,", insbase[1]);
        pr("%f>: ", insbase[2]);
        if (getpt("", (double *) 0, p) != G_PT) return;
        bcopy_((char *) insbase, (char *) p, 24L);
        modified = 1;
}

void c_units()
{
        int v = luprec;

        pr("Decimal units.  Number of digits to right of decimal point (0 to 8) <%d>: ", v);
        if (getint("", &v) == G_CAN || v < 0 || v > 8) return;
        luprec = v;
        v = auprec;
        pr("\nNumber of fractional places for display of angles (0 to 8) <%d>: ", v);
        if (getint("", &v) == G_CAN || v < 0 || v > 8) return;
        auprec = v;
        u_status();
}

static char *cnames[8] = { "", "RED", "YELLOW", "GREEN", "CYAN", "BLUE", "MAGENTA", "WHITE" };

static int parsecol(int *c)
{
        char *s = ibuf;
        int i;

        if (!scmpi(s, "BYLAYER")) { *c = 0; return 1; }
        if (!scmpi(s, "BYBLOCK")) { *c = 255; return 1; }
        for (i = 1; i < 8; i++) if (!scmpi(s, cnames[i]) || (ibuf[0] && !ibuf[1] && up_(ibuf[0]) == cnames[i][0]
                && i != 5)) { *c = i; return 1; }
        i = (int) str2d(&s);
        if (*s || i < 1 || i > 254) { pr("\nA color number or standard color name is required."); return 0; }
        *c = i;
        return 1;
}

int getcol(char *q, int *c)
{
        int k;

        do {
                k = getln(q, 0, (double *) 0, (double *) 0);
                if (k == G_CAN) return k;
                if (k == G_NUL) { if (*c < 0) *c = 0; return k; }
        } while (!parsecol(c));
        return G_PT;
}

static void ltlist()
{
        int i;

        u_text();
        pr("\n  Name             Description\n  ---------------- -----------------------------------");
        for (i = 0; i < NLT; i++) pr("\n  %s\t%s", ltype[i].name, ltype[i].desc);
}

int getlt(char *q, int *t)
{
        int k;

        for (;;) {
                k = getln(q, 0, (double *) 0, (double *) 0);
                if (k == G_CAN) return k;
                if (k == G_NUL) { if (*t < 0) *t = 0; return k; }
                if (ibuf[0] == '?') { ltlist(); continue; }
                if (!scmpi(ibuf, "BYLAYER")) { *t = 0; return G_PT; }
                if (!scmpi(ibuf, "BYBLOCK")) { *t = 255; return G_PT; }
                if ((k = lt_find(ibuf)) >= 0) { *t = k + 1; return G_PT; }
                pr("\nLinetype not found.  ? lists them.");
        }
}

static void prcol(int c)
{
        if (!c) pr("BYLAYER");
        else if (c == 255) pr("BYBLOCK");
        else if (c < 8) pr("%d (%s)", c, cnames[c]);
        else pr("%d", c);
}

void c_color()
{
        pr("New entity color <");
        prcol(ccol);
        getcol(">: ", &ccol);
}

static char *ltn(int t) { return t == 0 ? "BYLAYER" : t == 255 ? "BYBLOCK" : ltype[t - 1].name; }

void c_linetype()
{
        int k = getkw("?/Set: ", "? Set Load Create");

        if (k == 1) { ltlist(); return; }
        if (k > 2) { pr("\nThe linetypes are the ones of GSX: they are all loaded."); return; }
        if (k != 2) return;
        pr("\nNew entity linetype (or ?) <%s>: ", ltn(clt));
        getlt("", &clt);
}

void c_ltscale() { pr("The dashes of GSX have a fixed length on the screen."); }

/* a name with * and ? */
static int match(char *p, char *s)
{
        for (; *p; p++, s++) {
                if (*p == '*') {
                        if (!p[1]) return 1;
                        for (;; s++) { if (match(p + 1, s)) return 1; if (!*s) return 0; }
                }
                if (!*s || (*p != '?' && *p != *s)) return 0;
        }
        return !*s;
}

/* does the list a,b* have this name? */
static int inlist(char *l, char *n)
{
        char b[34];
        int k;

        while (*l) {
                for (k = 0; *l && *l != ','; l++) if (k < 32) b[k++] = *l;
                b[k] = 0;
                if (*l) l++;
                if (match(b, n)) return 1;
        }
        return 0;
}

void c_layer()
{
        char n[80];
        int k, i, v, any, regen = 0;
        char *q;

        for (;;) {
                k = getkw("\n?/Make/Set/New/ON/OFF/Color/Ltype/Freeze/Thaw: ",
                        "? Make Set New ON OFF Color Ltype Freeze Thaw");
                if (k < 1) break;
                v = -1;
                if (k == 7) { if (getcol("\nColor: ", &v) != G_PT || !v || v == 255) continue; }
                if (k == 8) { if (getlt("\nLinetype (or ?) <CONTINUOUS>: ", &v) == G_CAN) break; if (!v || v == 255) v = 1; }
                q = k == 1 ? "\nLayer name(s) for listing <*>: " : k == 2 ? "\nNew current layer: "
                        : k == 3 ? "\nNew current layer <%s>: " : k == 4 ? "\nNew layer name(s): "
                        : k == 5 ? "\nLayer name(s) to turn On: " : k == 6 ? "\nLayer name(s) to turn Off: "
                        : k == 7 || k == 8 ? "\nLayer name(s) for it <%s>: "
                        : k == 9 ? "\nLayer name(s) to Freeze: " : "\nLayer name(s) to Thaw: ";
                pr(q, layer[clay].name);
                i = getstr("", n, 80);
                if (i == G_CAN) break;
                if (i == G_NUL) {
                        if (k == 1) scpy(n, "*", 2);
                        else if (k == 7 || k == 8) scpy(n, layer[clay].name, 80);
                        else continue;
                }
                upper(n);
                if (k == 2 || k == 3) {
                        i = k == 2 ? lay_get(n) : lay_find(n);
                        if (i < 0) { pr("\nCannot find layer %s.", n); continue; }
                        if (layer[i].frz) { pr("\nCannot use a frozen layer."); continue; }
                        clay = i;
                        modified = 1;
                        continue;
                }
                if (k == 4) {
                        char *p = n, *s;
                        while (*p) {
                                for (s = p; *p && *p != ','; p++) ;
                                if (*p) *p++ = 0;
                                if (*s) { if (nlay == MAXLAY) pr("\nToo many layers."); else lay_get(s); }
                        }
                        modified = 1;
                        continue;
                }
                if (k == 1) { u_text(); pr("\n   Layer name        State      Color         Linetype"); u_more(); }
                for (i = any = 0; i < nlay; i++) {
                        if (!inlist(n, layer[i].name)) continue;
                        any = 1;
                        switch (k) {
                        case 1:
                                pr("\n%s %s", i == clay ? " *" : "  ", layer[i].name);
                                for (v = slen(layer[i].name); v < 18; v++) pr(" ");
                                pr(layer[i].frz ? "Frozen     " : layer[i].off ? "Off        " : "On         ");
                                prcol(layer[i].col);
                                pr("     %s", ltype[layer[i].lt - 1].name);
                                u_more();
                                break;
                        case 5: layer[i].off = 0; break;
                        case 6:
                                if (i == clay && getkw("\nReally want the CURRENT layer off? <N> ", "Yes No") != 1) break;
                                layer[i].off = 1;
                                break;
                        case 7: layer[i].col = v; break;
                        case 8: layer[i].lt = v; break;
                        case 9:
                                if (i == clay) pr("\nCannot freeze layer %s.  It is the CURRENT layer.", layer[i].name);
                                else layer[i].frz = 1;
                                break;
                        case 10: layer[i].frz = 0; break;
                        }
                }
                if (!any) pr("\nNo matching layer names found.");
                else if (k > 4) { regen = 1; modified = 1; }
                if (k == 1 && cancelled) break;
        }
        u_status();
        if (regen) { cancelled = 0; if (!textscr) v_regen(); else dlok = 0; }
}

void c_style()
{
        char n[16], f[16];
        STYLE *s;
        int k;

        pr("Text style name (or ?) <%s>: ", style[csty].name);
        k = getstr("", n, 16);
        if (k == G_CAN) return;
        if (k == G_NUL) scpy(n, style[csty].name, 16);
        if (n[0] == '?') {
                u_text();
                for (k = 0; k < nsty; k++) {
                        s = &style[k];
                        pr("\nStyle name: %s  Font: %s", s->name, s->font);
                        pr("\n   Height: %f  Width factor: %f", s->h, s->wf);
                        pr("  Obliquing angle: %a", s->ob);
                }
                return;
        }
        if ((k = sty_get(n)) < 0) { pr("\nToo many styles."); return; }
        s = &style[k];
        pr("\nFont file <%s>: ", s->font);
        if (getstr("", f, 16) == G_STR) {
                upper(f);
                for (n[0] = 0, k = 0; f[k]; k++) if (f[k] == '.') f[k] = 0;
                scpy(n, s->font, 14);
                scpy(s->font, f, 14);
                if (!v_loadshx(s)) { pr("\nCan't open font file %s.", addext(f, ".SHX")); scpy(s->font, n, 14); }
        }
        if (cancelled) return;
        pr("\nHeight <%f>: ", s->h);
        if (getdist("", (double *) 0, &s->h) == G_CAN) return;
        pr("\nWidth factor <%f>: ", s->wf);
        if (getnum("", &s->wf) == G_CAN) return;
        if (s->wf <= 0.0) s->wf = 1.0;
        pr("\nObliquing angle <%a>: ", s->ob);
        if (getnum("", &s->ob) == G_CAN) return;
        csty = s - style;
        pr("\n%s is now the current text style.", s->name);
        modified = 1;
}

/* ---- SETVAR */
extern double filrad, chama, chamb;
static struct { char *n; int *i; double *d; } svar[] = {
        { "APERTURE", &aperture, 0 }, { "PICKBOX", &pickbox, 0 }, { "OSMODE", &osmode, 0 }, { "COORDS", &coords, 0 },
        { "ORTHOMODE", &ortho, 0 }, { "SNAPMODE", &snap, 0 }, { "GRIDMODE", &grid, 0 }, { "FILLMODE", &fill, 0 },
        { "QTEXTMODE", &qtext, 0 }, { "BLIPMODE", &blips, 0 }, { "LUPREC", &luprec, 0 }, { "AUPREC", &auprec, 0 },
        { "TEXTSIZE", 0, &textsz }, { "FILLETRAD", 0, &filrad }, { "CHAMFERA", 0, &chama }, { "CHAMFERB", 0, &chamb },
        { "ATTMODE", &attmode, 0 }, { "ATTREQ", &attreq, 0 }, { "VIEWSCALE", 0, &vsc }, { 0, 0, 0 } };

int setvar(char *n)
{
        int i, v;
        double d;

        for (i = 0; svar[i].n; i++) if (!scmpi(n, svar[i].n)) break;
        if (!svar[i].n) return dm_var(n);
        if (svar[i].i) {
                v = *svar[i].i;
                pr("\nNew value for %s <%d>: ", svar[i].n, v);
                if (getint("", &v) == G_PT && v >= 0) *svar[i].i = v;
                if (luprec > 8) luprec = 8;
                if (auprec > 8) auprec = 8;
                if (pickbox > 50 || pickbox < 1) pickbox = 3;
                if (aperture > 100 || aperture < 2) aperture = 10;
        } else {
                d = *svar[i].d;
                pr("\nNew value for %s <%f>: ", svar[i].n, d);
                if (getnum("", &d) == G_PT && d >= 0.0 && svar[i].d != &vsc) *svar[i].d = d;
        }
        u_status();
        return 1;
}

void c_setvar()
{
        int i;

        if (getln("Variable name or ?: ", 0, (double *) 0, (double *) 0) != G_STR) return;
        if (ibuf[0] != '?') { if (!setvar(ibuf)) pr("\nUnknown variable name."); return; }
        u_text();
        for (i = 0; svar[i].n; i++) {
                pr("\n%s\t", svar[i].n);
                if (svar[i].i) pr("%d", *svar[i].i); else pr("%f", *svar[i].d);
                u_more();
        }
        dm_list();
}

/* ---- inquiry */
static void ppt(char *s, double *p)
{
        pr("\n%s X=%f", s, p[0]);
        pr("  Y=%f", p[1]);
}

static char *tname[] = { "", "POINT", "LINE", "CIRCLE", "ARC", "TEXT", "SOLID", "3DFACE", "POLYLINE",
        "BLOCK REFERENCE", "HATCH", "", "ATTRIBUTE DEFINITION", "ATTRIBUTE",
        "DIMENSION" };

static double plen, parea;
/* length and area (closed by a line) of the outline of e */
static void outline(ENT *e)
{
        PRIM *ps = pbuf;
        PRIM *p;
        int n = prims(e, ps, MAXPB), k;
        double l, x0, y0, s = 0.0, x = 0.0, y = 0.0, t;

        plen = 0.0;
        for (p = ps, k = 0; k < n; k++, p++) {
                if (!k) { x0 = x = p->x0; y0 = y = p->y0; }
                if (p->arc) {
                        double ax = p->x0, ay = p->y0, bx = p->x1, by = p->y1;
                        l = p->r * RAD(p->a1);
                        t = p->r * p->r * (RAD(p->a1) - sin(RAD(p->a1)));
                        if (hyp(ax - x, ay - y) > hyp(bx - x, by - y) + 1e-9 * p->r) {
                                ax = p->x1; ay = p->y1; bx = p->x0; by = p->y0; t = -t;
                        }
                        s += ax * by - bx * ay + t;
                        x = bx; y = by;
                } else {
                        l = hyp(p->x1 - p->x0, p->y1 - p->y0);
                        s += p->x0 * p->y1 - p->x1 * p->y0;
                        x = p->x1; y = p->y1;
                }
                plen += l;
        }
        if (n && e->type != T_HATCH) s += x * y0 - x0 * y;      /* (each loop of a hatch is closed) */
        parea = fabs(s) / 2.0;
}

static void list1(ENT *e)
{
        double *d = D(e);
        VERT *v;
        ENT *a;
        int k;

        pr("\n          %s", tname[e->type]);
        pr("   Layer: %s", layer[e->lay].name);
        if (e->col) { pr("   Color: "); prcol(e->col); }
        if (e->lt) pr("   Linetype: %s", ltn(e->lt));
        u_more();
        switch (e->type) {
        case T_POINT: ppt("      at point,", d); break;
        case T_LINE:
                ppt("    from point,", d); u_more();
                ppt("      to point,", d + 3); u_more();
                pr("\n   Length = %f,", hyp(d[3] - d[0], d[4] - d[1]));
                pr("  Angle in X-Y Plane = %a", ang(d[3] - d[0], d[4] - d[1]));
                pr("\n   Delta X = %f,", d[3] - d[0]);
                pr("  Delta Y = %f", d[4] - d[1]);
                break;
        case T_CIRCLE: case T_ARC:
                ppt("  center point,", d);
                pr("\n        radius   %f", d[3]);
                if (e->type == T_ARC) { pr("\n   start angle   %a", d[4]); pr("\n     end angle   %a", d[5]); }
                else {
                        pr("\n circumference   %f", 2.0 * PI * d[3]);
                        pr("\n          area   %f", PI * d[3] * d[3]);
                }
                break;
        case T_ATTDEF:
                pr("\n           tag   %s", att_tag(e));
                pr("\n        prompt   %s", att_prm(e));
        case T_TEXT:
                pr("\n   Style = %s", style[e->sty].name);
                ppt("   start point,", d);
                pr("\n        height   %f", d[3]);
                pr("\n          text   %s", (char *) (d + 9));
                pr("\nrotation angle   %a", d[4]);
                break;
        case T_SOLID: case T_FACE:
                for (k = 0; k < 4; k++) { ppt("   corner point,", d + 3 * k); u_more(); }
                break;
        case T_PLINE:
                pr(e->b & 1 ? "   Closed" : "   Open");
                for (v = V(e), k = 0; k < e->a && !cancelled; k++, v++) {
                        ppt("      at point,", &v->x);
                        if (v->bu != 0.0) pr("  bulge %f", v->bu);
                        if (v->w0 != 0.0 || v->w1 != 0.0) { pr("  width %f", (double) v->w0); pr("-%f", (double) v->w1); }
                        u_more();
                }
                outline(e);
                pr("\n          area   %f", parea);
                pr("\n     perimeter   %f", plen);
                break;
        case T_INSERT:
                pr("\n   Name = %s", block[e->a].name);
                ppt("      at point,", d);
                pr("\n   X scale %f", d[3]);
                pr("  Y scale %f", d[4]);
                pr("\nrotation angle   %a", d[6]);
                if (e->b > 1 || e->c > 1) pr("\n   %d columns, %d rows", e->b, e->c);
                for (k = 0; (a = att_nth(e, k)) != 0 && !cancelled; k++) {
                        u_more();
                        pr("\n   %s = ", att_tag(a));
                        pr("%s", (char *) (D(a) + 9));
                }
                break;
        case T_DIM:
                k = e->b & 7;
                pr("\n   type: %s", k == 0 ? "horizontal, vertical or rotated" : k == 1 ? "aligned" : k == 2 || k == 5 ? "angular"
                        : k == 3 ? "diameter" : k == 4 ? "radius" : "ordinate");
                ppt("  defining point,", d); u_more();
                if (k < 3 || k > 4) { ppt("  1st extension  defining point,", d + 4); u_more(); ppt("  2nd extension  defining point,", d + 6); u_more(); }
                if (k > 1 && k < 6) { ppt("  defining point,", d + 8); u_more(); }
                ppt("  text position,", d + 2);
                if (!k) pr("\n   rotation angle   %a", d[12]);
                pr("\n   text   %s", *(char *) (d + 14) ? (char *) (d + 14) : "<>");
                break;
        case T_HATCH:
                pr("\n   Pattern %s, %d points", e->b ? HP(e)->name : "SOLID", e->a);
                if (e->b) pr("\n   scale %f, angle %a", HP(e)->sc, HP(e)->ang);
                break;
        }
        u_more();
}

void c_list()
{
        int i;

        if (select_((ENT ***) 0) < 1) return;
        for (i = 0; i < nsel; i++) {            /* (here, not over the text) */
                sel[i]->fl &= ~F_SEL;
                if (vis(sel[i])) v_hilite(sel[i], 0);
        }
        u_text();
        for (i = 0; i < nsel && !cancelled; i++) list1(sel[i]);
}

void c_dblist()
{
        ENT *e;

        u_text();
        EACH(e) { if (u_key()) break; list1(e); if (cancelled) break; }
}

void c_id()
{
        double p[3];

        if (getpt("Point: ", (double *) 0, p) == G_PT) ppt("", p);
}

void c_dist()
{
        double p[3], q[3];

        if (getpt("First point: ", (double *) 0, p) != G_PT) return;
        if (getpt("  Second point: ", p, q) != G_PT) return;
        pr("\nDistance = %f", hyp(q[0] - p[0], q[1] - p[1]));
        pr("  Angle in X-Y Plane = %a", ang(q[0] - p[0], q[1] - p[1]));
        pr("\nDelta X = %f", q[0] - p[0]);
        pr("  Delta Y = %f", q[1] - p[1]);
}

void c_area()
{
        double p[3], q[3], f[3], s = 0.0, l = 0.0;
        int k = getpt("<First point>/Entity: ", (double *) 0, p), n = 1;
        ENT *e;

        if (k == G_STR && kw("Entity")) {
                if (!(e = pickone("\nSelect circle or polyline: ", p))) return;
                if (e->type != T_CIRCLE && e->type != T_PLINE && e->type != T_HATCH) {
                        pr("\nEntity selected is not a circle or 2D polyline.");
                        return;
                }
                outline(e);
                s = parea * 2.0; l = plen;
        } else {
                if (k != G_PT) return;
                f[0] = p[0]; f[1] = p[1];
                while ((k = getpt("\nNext point: ", p, q)) == G_PT) {
                        s += p[0] * q[1] - q[0] * p[1];
                        l += hyp(q[0] - p[0], q[1] - p[1]);
                        p[0] = q[0]; p[1] = q[1];
                        n++;
                }
                if (k == G_CAN || n < 3) return;
                s += p[0] * f[1] - f[0] * p[1];
                l += hyp(f[0] - p[0], f[1] - p[1]);
        }
        pr("\nArea = %f", fabs(s) / 2.0);
        pr(",  Perimeter = %f", l);
}

void c_status()
{
        ENT *e;
        long n = 0;
        double b[4];

        u_text();
        EACH(e) n++;
        pr("\n%l entities in %s", n, dwgname[0] ? dwgname : "(no name)");
        pr("\nLimits are            X:  %f  %f", lim[0], lim[2]);
        pr("\n                      Y:  %f  %f", lim[1], lim[3]);
        if (plan && v_ext(b)) {
                pr("\nDrawing uses          X:  %f  %f", b[0], b[2]);
                pr("\n                      Y:  %f  %f", b[1], b[3]);
        }
        pr("\nInsertion base is     X:  %f  Y:  %f", insbase[0], insbase[1]);
        pr("\nView centre           X:  %f  Y:  %f", vcx, vcy);
        pr("\nSnap resolution is    X:  %f  Y:  %f", snapsp[0], snapsp[1]);
        pr("\nGrid spacing is       X:  %f  Y:  %f", gridsp[0], gridsp[1]);
        pr("\nCurrent layer:        %s", layer[clay].name);
        pr("\nCurrent color:        ");
        prcol(ccol);
        pr("\nCurrent linetype:     %s", ltn(clt));
        pr("\nFill %s  Grid %s", fill ? "on" : "off", grid ? "on" : "off");
        pr("  Ortho %s  Qtext %s", ortho ? "on" : "off", qtext ? "on" : "off");
        pr("  Snap %s", snap ? "on" : "off");
        pr("\nFree memory: %l bytes.   Display list %s", freemem(), dlfull ? "full" : "ok");
        pr("\nAt most: %d blocks, %d layers, %d styles, %d views,", MAXBLK, MAXLAY, MAXSTY, MAXVIEW - 1);
        pr("\n         %d objects selected, %d segments to TRIM or HATCH, %d points in a hatch,\n         %d vertices in a PLINE",
                MAXSEL, MAXPB, h_max(), MAXPV);
}

/* ---- files */
void c_files()
{
        char n[FNLEN], m[FNLEN], *spec;
        int k = 0, i;

        u_text();
        for (;;) {
                pr("\n\nFile Utility Menu\n\n  0.  Exit File Utility Menu\n  1.  List Drawing files (DXF, DWG)");
                pr("\n  2.  List user specified files\n  3.  Delete files\n  4.  Rename files\n");
                k = 0;
                if (getint("\nEnter selection (0 to 4) <0>: ", &k) == G_CAN) return;
                switch (k) {
                case 0: return;
                case 1: spec = 0; break;
                case 2: if (getstr("\nEnter file search specification: ", n, FNLEN) != G_STR) continue; spec = n; break;
                case 3:
                        if (getstr("\nEnter file name: ", n, FNLEN) != G_STR) continue;
                        dos_delete(n);
                        pr(DOS_ERR ? "\nCannot delete it." : "\n1 file deleted.");
                        continue;
                case 4:
                        if (getstr("\nEnter current filename: ", n, FNLEN) != G_STR) continue;
                        if (getstr("\nEnter new filename: ", m, FNLEN) != G_STR) continue;
                        dos_rename(n, m);
                        pr(DOS_ERR ? "\nCannot rename it." : "\nFile renamed.");
                        continue;
                default: continue;
                }
                pr("\n");
                i = 0;
                for (k = sys_dir(spec, m); k; k = sys_next(m)) {
                        pr("%s", m);
                        for (k = slen(m); k < sys_dirw + 3; k++) pr(" ");
                        if (!(++i % (COLS / (sys_dirw + 3)))) { pr("\n"); u_more(); if (cancelled) return; }
                }
                pr("\n%d files", i);
        }
}

static int save(char *name)
{
        pr("\nWriting %s ...", name);
        if (!dxf_save(name)) { pr("\n** Cannot write the file (disk full?) **"); return 0; }
        return 1;
}

static int dosave()
{
        char n[FNLEN];
        int k;

        if (dwgname[0]) pr("\nFile name <%s>: ", dwgname); else pr("\nFile name: ");
        k = getstr("", n, FNLEN);
        if (k == G_CAN || (k == G_NUL && !dwgname[0])) return 0;
        scpy(n, addext(k == G_NUL ? dwgname : n, ".DXF"), FNLEN);
        if (isext(n, ".DWG")) { pr("\nDrawings are saved as DXF."); chgext(n, ".DXF"); }
        if (!save(n)) return 0;
        scpy(dwgname, n, FNLEN);
        modified = 0;
        return 1;
}
void c_save() { dosave(); }
void c_end()
{
        if (dwgname[0] ? !save(dwgname) : !dosave()) return;
        modified = 0;
        quitting = 1;
}

void c_quit()
{
        if (modified && getkw("Really want to discard all changes to drawing? ", "Yes No") != 1) return;
        quitting = 1;
}

/* a new drawing, with its settings */
static void newdwg()
{
        db_new();
        lim[0] = lim[1] = 0.0; lim[2] = 12.0; lim[3] = 9.0;
        snap = grid = ortho = qtext = osmode = 0;
        fill = blips = attmode = attreq = 1;
        snapsp[0] = snapsp[1] = 1.0;
        gridsp[0] = gridsp[1] = 0.0;
        textsz = 0.2;
        nzst = 0;
        insbase[0] = insbase[1] = insbase[2] = 0.0;
        lastpt[0] = lastpt[1] = lastpt[2] = 0.0;
        v_dir(0.0, 0.0, 1.0);
        zbox(lim[0], lim[1], lim[2], lim[3]);
}

/* NAME.DXF, and if there is not one, NAME.DWG */
static int opendwg(char *name)
{
        int k, dwg;

        newdwg();
        scpy(dwgname, addext(name, ".DXF"), FNLEN);
        dwg = isext(dwgname, ".DWG");
        if (!hasext(name)) {
                if (f_open(dwgname)) f_close_r();
                else {
                        scpy(dwgname, addext(name, ".DWG"), FNLEN);
                        if (f_open(dwgname)) { f_close_r(); dwg = 1; }
                        else scpy(dwgname, addext(name, ".DXF"), FNLEN);
                }
        }
        if (!f_open(dwgname)) { pr("\n** Cannot find %s **", dwgname); dwgname[0] = 0; return 0; }
        f_close_r();
        sys_where(dwgname);                     /* SAVE leaves it in the same disk */
        pr("\nLoading %s ...", dwgname);
        k = dwg ? dwg_load(dwgname) : dxf_load(dwgname, 0);
        if (!k) { dwgname[0] = 0; return 0; }
        if (dwg) {
                chgext(dwgname, ".DXF");
                pr("\nSAVE will write it as %s.", dwgname);
        }
        if (vsc == 0.0) { vsc = 1.0; if (!cancelled) {
                zoomall(1);                     /* (the limits of a DWG are not read) */
                if (dwg && plan) for (k = 0; k < 4; k++) lim[k] = ebox[k];
        } }
        if (vsc <= 0.0) vsc = 1.0;
        modified = 0;
        return 1;
}

void c_new()
{
        if (modified && getkw("Really want to discard all changes to drawing? ", "Yes No") != 1) return;
        newdwg();
        dwgname[0] = 0;
        u_graph();
        v_regen();
        u_status();
}

void c_dxfout()
{
        char n[FNLEN];
        int k;

        if (dwgname[0]) pr("File name <%s>: ", dwgname); else pr("File name: ");
        k = getstr("", n, FNLEN);
        if (k == G_CAN || (k == G_NUL && !dwgname[0])) return;
        scpy(n, addext(k == G_NUL ? dwgname : n, ".DXF"), FNLEN);
        if (!scmp(n + slen(n) - 4, ".DWG")) { pr("\nDrawings are saved as DXF."); return; }
        save(n);
}

/* into an empty drawing it is all of it; else, its entities */
void c_dxfin()
{
        char n[FNLEN];

        if (getstr("File name: ", n, FNLEN) != G_STR) return;
        if (!first()) {
                if (!opendwg(n)) { dwgname[0] = 0; }
                u_graph();
                v_regen();
        } else {
                scpy(n, addext(n, ".DXF"), FNLEN);
                if (!dxf_load(n, 1)) pr("\nCan't open file %s.", n);
        }
        u_status();
}

void c_script()
{
        char n[FNLEN];

        if (getstr("Script file: ", n, FNLEN) != G_STR) return;
        if (!script_open(addext(n, ".SCR"))) pr("\nCan't open file %s.", addext(n, ".SCR"));
}

void c_delay()
{
        int ms = 0;
        long t;

        if (getint("Delay time in milliseconds: ", &ms) != G_PT) return;
        for (t = k_ticks() + ms / 20; k_ticks() < t && !u_key(); ) k_idle();
}

/* ---- undo */
static void undo1(int dir)
{
        nsel = nprev;           /* what is gone cannot be Previous */
        u_step(dir);
        sel_off();
}

void c_u() { if (!ulev) pr("Everything has been undone."); else { undo1(-1); u_graph(); } }
void c_redo() { if (ulev >= umax) pr("Nothing to redo."); else { undo1(1); u_graph(); } }
void c_undo()
{
        int n = 0;

        if (getint("Number of commands to undo <1>: ", &n) == G_CAN) return;
        if (n < 1) n = 1;
        while (n-- && ulev) undo1(-1);
        if (n >= 0) pr("\nEverything has been undone.");
}

/* ---- the commands */
extern void c_point(), c_line(), c_circle(), c_arc(), c_pline(), c_donut(), c_polygon(), c_ellipse(), c_solid(),
        c_trace(), c_text(), c_hatch(), c_block(), c_wblock(), c_insert(), c_minsert(), c_dim(), c_dim1();
extern void c_attdef(), c_attdisp(), c_attedit(), c_attext();
extern void c_erase(), c_oops(), c_move(), c_copy(), c_rotate(), c_scale(), c_mirror(), c_stretch(), c_array(),
        c_break(), c_trim(), c_extend(), c_fillet(), c_chamfer(), c_offset(), c_explode(), c_divide(), c_measure(),
        c_chprop(), c_change(), c_pedit(), c_plot();
void c_help();

/* f: 1 it can be transparent; 2 an alias: not in HELP */
static struct { char *n; void (*f)(); int fl; } cmds[] = {
        { "APERTURE", c_aperture, 0 }, { "ARC", c_arc, 0 }, { "AREA", c_area, 0 }, { "ARRAY", c_array, 0 },
        { "ATTDEF", c_attdef, 0 }, { "ATTDISP", c_attdisp, 0 }, { "ATTEDIT", c_attedit, 0 }, { "ATTEXT", c_attext, 0 },
        { "BASE", c_base, 0 }, { "BLIPMODE", c_blipmode, 0 }, { "BLOCK", c_block, 0 }, { "BREAK", c_break, 0 }, { "CHAMFER", c_chamfer, 0 },
        { "CHANGE", c_change, 0 }, { "CHPROP", c_chprop, 0 }, { "CIRCLE", c_circle, 0 }, { "COLOR", c_color, 0 },
        { "COPY", c_copy, 0 }, { "DBLIST", c_dblist, 0 }, { "DELAY", c_delay, 0 }, { "DIM", c_dim, 0 },
        { "DIM1", c_dim1, 0 }, { "DIST", c_dist, 0 }, { "DIVIDE", c_divide, 0 }, { "DONUT", c_donut, 0 },
        { "DTEXT", c_text, 0 }, { "DXFIN", c_dxfin, 0 }, { "DXFOUT", c_dxfout, 0 }, { "ELLIPSE", c_ellipse, 0 },
        { "END", c_end, 0 }, { "ERASE", c_erase, 0 }, { "EXPLODE", c_explode, 0 }, { "EXTEND", c_extend, 0 },
        { "FILES", c_files, 0 }, { "FILL", c_fill, 0 }, { "FILLET", c_fillet, 0 }, { "GRID", c_grid, 0 },
        { "HATCH", c_hatch, 0 }, { "HELP", c_help, 1 }, { "ID", c_id, 0 }, { "INSERT", c_insert, 0 },
        { "LAYER", c_layer, 0 }, { "LIMITS", c_limits, 0 }, { "LINE", c_line, 0 }, { "LINETYPE", c_linetype, 0 },
        { "LIST", c_list, 0 }, { "LTSCALE", c_ltscale, 0 }, { "MEASURE", c_measure, 0 }, { "MINSERT", c_minsert, 0 },
        { "MIRROR", c_mirror, 0 }, { "MOVE", c_move, 0 }, { "NEW", c_new, 0 }, { "OFFSET", c_offset, 0 },
        { "OOPS", c_oops, 0 }, { "ORTHO", c_ortho, 0 }, { "OSNAP", c_osnap, 0 }, { "PAN", c_pan, 1 },
        { "PEDIT", c_pedit, 0 }, { "PLAN", c_plan, 0 }, { "PLINE", c_pline, 0 }, { "PLOT", c_plot, 0 }, { "POINT", c_point, 0 },
        { "POLYGON", c_polygon, 0 }, { "QTEXT", c_qtext, 0 }, { "QUIT", c_quit, 0 }, { "REDO", c_redo, 0 },
        { "REDRAW", c_redraw, 1 }, { "REGEN", c_regen, 0 }, { "ROTATE", c_rotate, 0 }, { "SAVE", c_save, 0 },
        { "SCALE", c_scale, 0 }, { "SCRIPT", c_script, 0 }, { "SETVAR", c_setvar, 1 }, { "SNAP", c_snap, 0 },
        { "SOLID", c_solid, 0 }, { "STATUS", c_status, 0 }, { "STRETCH", c_stretch, 0 }, { "STYLE", c_style, 0 },
        { "TEXT", c_text, 0 }, { "TRACE", c_trace, 0 }, { "TRIM", c_trim, 0 }, { "U", c_u, 0 },
        { "UNDO", c_undo, 0 }, { "UNITS", c_units, 0 }, { "VIEW", c_view, 1 }, { "VPOINT", c_vpoint, 0 },
        { "WBLOCK", c_wblock, 0 }, { "ZOOM", c_zoom, 1 },
        { "A", c_arc, 2 }, { "C", c_circle, 2 }, { "CP", c_copy, 2 }, { "DOUGHNUT", c_donut, 2 }, { "E", c_erase, 2 },
        { "L", c_line, 2 }, { "LA", c_layer, 2 }, { "M", c_move, 2 }, { "P", c_pan, 3 }, { "PL", c_pline, 2 },
        { "R", c_redraw, 3 }, { "Z", c_zoom, 3 }, { "?", c_help, 3 }, { 0, 0, 0 } };

void c_help()
{
        int i, n = 0, k;

        u_text();
        pr("\nCommands:\n");
        for (i = 0; cmds[i].n; i++) {
                if (cmds[i].fl & 2) continue;
                pr(cmds[i].fl & 1 ? "'%s" : " %s", cmds[i].n);
                for (k = slen(cmds[i].n); k < 11; k++) pr(" ");
                if (!(++n & 7)) { pr("\n"); u_more(); if (cancelled) return; }
        }
        pr("\n' can be used inside another command: 'ZOOM.  L A C E M CP P Z R LA PL: short names.");
        pr("\nPoints: x,y  @dx,dy  @dist<angle  @ (the last one)   or END MID CEN NOD QUA INT INS PER TAN NEA,");
        pr("\nand then the mouse: left button = pick, right = ENTER.  Cursor keys + ENTER also pick.");
        pr("\nF1 text/drawing  F2 coordinates  F3 grid  F4 ortho  F5 snap  ^C or ESC cancel  ENTER repeats");
        pr("\n(or ^T, ^D, ^G, ^O, ^B)");
}

static char lastcmd[14];
int docmd(char *name)
{
        char n[14];
        int i;

        scpy(n, name, 14);
        upper(n);
        for (i = 0; cmds[i].n; i++) if (!scmp(cmds[i].n, n)) break;
        if (!cmds[i].n) {
                pr("\nUnknown command \"%s\".  Type ? for list of commands.", n);
                return 0;
        }
        if (inapos) {
                if (!(cmds[i].fl & 1)) { pr("\n%s cannot be used transparently.", n); return 0; }
                pr("\n>>");
                (*cmds[i].f)();
                return 1;
        }
        scpy(lastcmd, n, 14);
        if (freemem() < 40000L && scmp(n, "U") && scmp(n, "UNDO") && scmp(n, "REDO") && scmp(n, "OOPS")
            && db_pack(freemem() / 4 + 500) && !packed++)
                pr("\nLittle memory: what is erased goes away, and U can only undo the last commands.");
        u_new();
        pr(" ");
        (*cmds[i].f)();
        if (cancelled) scripting = 0;
        cancelled = 0;
        if (nsel) sel_off();
        return 1;
}

static void editor()
{
        int k;

        quitting = 0;
        textscr = 0;
        cancelled = 0;
        lastcmd[0] = 0;
        u_init();
        v_regen();
        while (!quitting) {
                cancelled = 0;
                k = getln("\nCommand: ", I_NOPT, (double *) 0, (double *) 0);
                if (k == G_STR) docmd(ibuf[0] == '\'' ? ibuf + 1 : ibuf);
                else if (k == G_NUL && lastcmd[0]) { pr("%s", lastcmd); docmd(lastcmd); }
        }
        quitting = 0;
        cancelled = 0;
}

static char prompt1[] = "\nEnter NAME of drawing: ";
static void mainmenu()
{
        char n[FNLEN];
        int k;

        for (;;) {
                cancelled = 0;
                pr("\n\n\n\n    Alea's C A D  -  2D drawing for the Sinclair QL (%s%s)\n      (C) 2026 Alvaro Alea.\n\nMain Menu\n", sys_os, COLS > 70 ? " edition" : "");
                pr("\n    0.  Exit\n    1.  Begin a NEW drawing\n    2.  Edit an EXISTING drawing");
                pr("\n    6.  File Utilities\n");
                k = -1;
                if (getint("\nEnter selection: ", &k) != G_PT) continue;
                switch (k) {
                case 0: return;
                case 1:
                        k = getstr(prompt1, n, FNLEN);
                        if (k == G_CAN) continue;
                        newdwg();
                        dwgname[0] = 0;
                        if (k == G_STR) scpy(dwgname, addext(n, ".DXF"), FNLEN);
                        editor();
                        u_fresh();
                        break;
                case 2:
                        if (dwgname[0]) pr("\nEnter NAME of drawing <%s>: ", dwgname); else pr(prompt1);
                        k = getstr("", n, FNLEN);
                        if (k == G_CAN || (k == G_NUL && !dwgname[0])) continue;
                        if (opendwg(k == G_NUL ? dwgname : n)) { editor(); u_fresh(); }
                        break;
                case 6: c_files(); break;
                }
        }
}

int main(int argc, char *arg)
{
        char n[FNLEN];

        if (!sys_init(arg, n)) return 1;
        v_open();
        v_init();
        u_fresh();
        newdwg();
        v_loadshx(&style[0]);
        if (!style[0].shx || !v_fontok()) pr("%s is not here: there will be no texts.\n", addext("SIMPLEX", ".SHX"));
        if (n[0] && opendwg(n)) { editor(); u_fresh(); }
        mainmenu();
        v_close();
        sys_end();
        return 0;
}
