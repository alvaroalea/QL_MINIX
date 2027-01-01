/* SPDX-License-Identifier: GPL-2.0-or-later
 * Copyright (C) 2026 Alvaro Alea
 *
 * cad.h - CAD, a 2D drawing program for CP/M-68K or QDOS, and GSX, or Minix and MGR
 * int is 16 bits. No static functions with the same name: c68asm.py joins all. */

typedef unsigned char uc;
typedef unsigned int ui;
typedef unsigned long ul;

/* the screen, as GSX says (v_open), and what is on it (v_layout): the size of
 * the letter of GSX rules the lines of text, the menu and the drawing area */
extern int scrw, scrh;                  /* pixels */
extern int wx1, wy0, wy1;               /* the drawing area */
extern int cw, chh, tcols, trows, cmdy; /* cell of the letter in use */
extern int menx, menn;
extern double asp;                      /* width / height of a pixel */
#define WX0 0
#define WX1 wx1
#define WY0 wy0
#define WY1 wy1
#define WCX ((WX1 + 1) >> 1)
#define WCY ((WY0 + WY1 + 1) >> 1)
#define ASP asp
#define CMDY cmdy                       /* the two lines of commands */
#define COLS tcols                      /* characters in a line */
#define ROWS trows
#define HCOL 130                        /* no more than these */
#define HROW 32
#define MENX menx                       /* menu at the right: 9 characters */
#define MENW 9
#define MENN menn

/* the limits: v_init chooses them with the free memory, and takes there the room for them.
 * With 640K, and at most: */
extern int maxsel;      /* 1400 - 30000  selected objects (a line is 80 bytes) */
extern int maxpick;     /* 7400 - 30000  found by one window, in the place of the segments */
extern int maxpb;       /* 400 - 8000    segments, for TRIM, HATCH, AREA... */
extern int maxpv;       /* 740 - 14800   vertices of PLINE and POLYGON, in the same place */
extern int maxos;       /* 160 - 2000    segments under the aperture, for OSNAP */
extern int maxblk;      /* 120 - 4000 */
extern int maxlay;      /* 64 - 250      (a layer is a byte in ENT) */
extern int maxsty;      /* 8 - 64 */
extern int maxview;     /* 12 - 100 */

/* ---- the drawing: records one after another, all of them (ENT, data).
 * ulev = commands done. A record is there if born <= ulev and not
 * (0 < died <= ulev): U and REDO only change ulev */
#define T_DEAD 0
#define T_POINT 1       /* x y z */
#define T_LINE 2        /* x y z  x y z */
#define T_CIRCLE 3      /* x y z r */
#define T_ARC 4         /* x y z r a0 a1 (degrees) */
#define T_TEXT 5        /* x y z h rot width oblique ax ay, string; a, b: 72, 73 */
#define T_SOLID 6       /* 4 points, in the order of SOLID; a = 1: TRACE */
#define T_FACE 7        /* 4 points; a = hidden edges */
#define T_PLINE 8       /* VERT[a]; b = flags (70), c, d2 = 71, 72 */
#define T_INSERT 9      /* x y z sx sy sz rot dcol drow; a = block, b, c = columns, rows */
#define T_HATCH 10      /* x y [a]; b = 1: HPAT and its HFAM, 0: SOLID; c = 1: with bridges (see hatch.c) */
#define T_BLOCK 11      /* base x y z, and inside its records; a = number */
#define T_ATTDEF 12     /* as T_TEXT; c = AF_, d2 = 73; the default value, the tag, the prompt */
#define T_ATTRIB 13     /* the same, only inside a T_INSERT, after its numbers */
#define T_DIM 14        /* 6 points x y (DXF 10 11 13 14 15 16), 50, 40, the text; from D(e) + c, its picture.
                         * b = DXF 70; d2 = number of its block while it is saved */
#define AF_INV 1
#define AF_CON 2
#define AF_VER 4
#define AF_PRE 8

typedef struct ent {
        long size;              /* with this header and what is inside */
        uc type, fl;
        uc lay, col;            /* colour: 0 BYLAYER, 255 BYBLOCK */
        uc lt, sty;             /* line type: 0 BYLAYER, 255 BYBLOCK, n + 1 */
        ui born, died;
        int a, b, c, d2;
        int pad;
} ENT;
#define D(e) ((double *) ((e) + 1))
#define NEXT(e) ((ENT *) ((char *) (e) + (e)->size))
#define F_SEL 1
#define ATT0(e) ((ENT *) (D(e) + 9))     /* of a T_INSERT: up to NEXT(e) */

/* the pattern of a T_HATCH: where it starts, scale, angle; and its families of lines: angle, a point,
 * from a line to the next (along it and across), dashes. As in ACAD.PAT */
typedef struct { double x, y, sc, ang; char name[20]; int mir, nf; } HPAT;
typedef struct { float a, x, y, dx, dy, d[6]; int nd, pad; } HFAM;
#define HP(e) ((HPAT *) (D(e) + 2L * (e)->a))

#define DIM0(e) ((ENT *) ((char *) D(e) + (e)->c))

typedef struct { double x, y, z, bu; float w0, w1; } VERT;
#define V(e) ((VERT *) ((e) + 1))

typedef struct { char name[32]; int col; uc lt, off, frz, used; } LAYER;
#define MAXLAY maxlay
typedef struct { char name[32]; ENT *e; } BLOCK;
#define MAXBLK maxblk
typedef struct { char *name, *desc; int gsx; char *pat; } LTYPE;
#define NLT 9
typedef struct { char name[16]; char font[14]; double h, wf, ob; char *shx; } STYLE;
#define MAXSTY maxsty
typedef struct { char name[16]; double x, y, h, dir[3]; } VIEW;
#define MAXVIEW maxview

/* matrix: x' = c0 x + c2 y + c4 z + t0, y' = c1 x + c3 y + c5 z + t1 */
typedef struct { ul m; int e, s; } XC;
typedef struct { XC c[6]; long t[4]; } XF;
typedef struct { double c[6], t[2]; XF x; } VM;

/* affine map of the edit commands: turn, scale, mirror and move */
typedef struct { double a, b, c, d, tx, ty, s, rot; int mir; double phi; } TR;

/* cadasm.s */
extern int xf_pt(double *p, XF *x, long *out);
extern void v_seg(long *a, long *b);
extern int isin(ui a);
extern void s_clear(void);
extern int s_save(void), s_rest(void);
extern void s_cross(int x, int y);
extern void s_xline(int x0, int y0, int x1, int y1);
extern void digs8(char *b, long v);
extern long vwin[4], vext[4];
extern int vmode, vhit, vclip, vn, vbuf[], mx, my, mbut;
#define VM_DRAW 0
#define VM_HIT 1
#define VM_WIN 2
#define VM_EXT 3

/* ---- the system: cpm.c and cpm.s, qdos.c and qdos.s, or minix.c. All that is different in
 * them is there */
#define FNLEN 44                        /* a file name, with its drive and the 0 */
extern char sys_os[];                   /* its name */
extern int sys_dirw;                    /* width of a name in a list of files */
extern char *memlo, *memtop;            /* the free memory */
/* the start: 0 = it cannot be, and it has said why. n = the drawing that was asked for, or "" */
extern int sys_init(char *arg, char *n);
extern void sys_end(void);
extern void gsx_go(long *pb);
extern int k_get(void);                 /* scan << 8 | character, 0 if there is no key */
extern int k_shift(void);               /* 2 SHIFT, 4 CTRL, 8 ALT */
extern long k_ticks(void);              /* 50 Hz */
extern void k_idle(void), k_bell(void); /* wait for the next interrupt */
/* k_get and k_idle also bring the mouse: mx, my and, in mbut, the buttons that went down */
extern int lst_ok(void);                /* the printer takes a character */
extern void lst_out(int c);
/* names. Extensions are written ".DXF" here, whatever the system does with them */
extern char *addext(char *name, char *ext);     /* only if it has none */
extern int hasext(char *name), isext(char *name, char *ext);
extern void chgext(char *name, char *ext);      /* name has room for FNLEN */
extern void sys_base(char *d, char *name);      /* the name alone, for a block: 31 letters */
extern void sys_tmp(char *tmp, char *name);     /* another file, where name is */
/* files, as in the library of DRI: DOS_ERR != 0 if it could not be */
extern int sys_open(char *name);        /* to read, also from where the program is */
extern void sys_where(char *name);      /* and then its drive goes in the name */
extern int dos_open(char *n, int m), dos_create(char *n, int a), dos_close(int h);
extern int dos_delete(char *n), dos_rename(char *o, char *n);
extern long dos_read(int h, int n, char *b), dos_write(int h, int n, char *b);
extern int DOS_ERR;
/* a list of files: 0 = there are no more. spec 0 = the drawings */
extern int sys_dir(char *spec, char *n), sys_next(char *n);

/* libgem */
extern double sin(double x), cos(double x), atan2(double y, double x), sqrt(double x);
extern double tan(double x), floor(double x), fabs(double x), atan(double x);

/* util.c */
extern int slen(char *s), scmp(char *a, char *b), sncmpi(char *a, char *b, int n);
extern int scmpi(char *a, char *b);
extern int up_(int c);
extern void scpy(char *d, char *s, int max), upper(char *s), bcopy_(char *d, char *s, long n);
extern void bzero_(char *d, long n);
extern double str2d(char **pp), p10(int n);
extern int isnum(char *s);
extern char *fmtd(char *b, double v, int prec), *fmti(char *b, long v);
extern int fmtf(char *b, char *f, int *ap);
extern void pr(char *fmt, ...);
extern double hyp(double x, double y), ang(double x, double y), norm(double a);
extern double dmin(double a, double b), dmax(double a, double b);
#define PI 3.14159265358979323846
#define RAD(a) ((a) * 0.017453292519943296)
#define DEG(a) ((a) * 57.295779513082321)

/* db.c */
extern char *arena, *aend, *atop;
extern ui ulev, umax;
extern int modified;
extern LAYER *layer;
extern BLOCK *block;
extern LTYPE ltype[];
extern STYLE *style;
extern VIEW *view;
extern int nlay, nblk, nsty, nview, clay, ccol, clt, csty;
extern ENT *inblk;
extern int vis(ENT *e);
extern ENT *e_new(int type, long bytes), *e_dup(ENT *e), *e_line(double x0, double y0, double x1, double y1);
extern void e_kill(ENT *e), e_show(ENT *e), e_drop(ENT *e), e_like(ENT *e, ENT *o);
extern int db_pack(long min), packed;
extern ENT *e_fwd(ENT *e);
extern void u_new(void), u_touch(void), db_new(void);
extern int blk_uses(int in, int k, int lev), ent_uses(ENT *e, int k, int lev);
extern double insbase[3];
extern int u_step(int dir);
extern int lay_find(char *n), lay_get(char *n), blk_find(char *n), blk_get(char *n), lt_find(char *n);
extern int sty_get(char *n);
extern ENT *first(void), *more(ENT *e);
#define EACH(e) for (e = first(); e; e = more(e))

/* view.c */
extern void s_text(int x, int y, char *s, int n, int att);
extern void v_font(int big), v_layout(void), v_size(void);
extern double vcx, vcy, vsc, vdir[3], vax[3], vay[3], lim[4];
extern VM vm0;
extern int dlok, fcol, vbad;
extern double textsz, gridsp[2], snapsp[2];
extern void v_busy(int on), v_tick(void);
extern long freemem(void);
extern int room(long n);         /* is there place for n bytes more in the drawing? */
extern void t_just(ENT *e), v_grid(void);
extern int grid, snap, ortho, fill, qtext, blips, plan;
extern void v_set(void), v_dir(double x, double y, double z), v_init(void), v_open(void), v_close(void);
extern void v_flush(void), v_ent(ENT *e), v_regen(void), v_redraw(void), v_frame(void);
extern void v_temp(ENT *e, int black);
extern void v_kill(ENT *e), v_log(ENT *e), v_hilite(ENT *e, int on);
extern int v_ext(double *box);
extern void v_remap(void);
extern void v_ident(VM *m), v_insert(VM *o, VM *n, ENT *e, int i, int j);
extern void v_wpt(double *p, long *out), v_unproj(int px, int py, double *p);
extern int v_pick(int x0, int y0, int x1, int y1, int mode, ENT **out, int max);
extern int v_loadshx(STYLE *s);
extern double v_textw(ENT *e);
extern int v_fontok(void);
extern void v_fillpoly(long *p, int n, int col);
extern int vbad;
#define MAXFP 140       /* points of an area for GSX */
extern int dlfull, v_dlfree(void);
extern void v_dlnew(void);
extern int aci2ql(int c);

/* ui.c */
extern char ibuf[];             /* the last answer, as it was typed */
extern int inapos;
extern int textscr, coords, scripting, cancelled;
extern double lastpt[3];
extern int osmode, aperture, pickbox;
extern void u_puts(char *s), u_status(void), u_menu(char *page), u_graph(void), u_text(void);
extern void u_init(void), u_more(void), u_fresh(void);
extern int inmenu;
extern int winch;              /* the window has changed (only minix.c): all has to be drawn again */
extern int u_key(void);         /* a key is waiting that means cancel? */
extern int getln(char *prompt, int flags, double *base, double *pt);
#define I_STR 1         /* blanks are text */
#define I_RECT 2        /* rubber rectangle from base, not a line */
#define I_NOPT 4        /* no point is wanted */
#define I_NORUB 8
#define I_NOORT 16
#define G_CAN (-1)
#define G_NUL 0
#define G_PT 1
#define G_STR 2
extern int getpt(char *prompt, double *base, double *pt);
extern int getrect(char *prompt, double *base, double *pt), oswords(char *s);
extern int getdist(char *prompt, double *base, double *v);
extern int getang(char *prompt, double *base, double *v);
extern int getnum(char *prompt, double *v), getint(char *prompt, int *v);
extern int getstr(char *prompt, char *b, int max);
extern int getkw(char *prompt, char *words);
extern int kw(char *words);
extern int parsept(char *s, double *pt);
extern int select_(ENT ***list);
extern ENT *pickone(char *prompt, double *pt);
extern double winp[4];
extern int wasx;
extern int script_open(char *name);
extern ENT **sel, **pickv;
extern int nsel, nprev;
extern void sel_off(void), prompt_(char *s);
#define MAXSEL maxsel
extern void blip(double *p);

/* geom.c */
/* a segment, or an arc from a0, a1 degrees more (360 = circle) */
typedef struct { int arc; double x0, y0, x1, y1, cx, cy, r, a0, a1; } PRIM;
#define MAXPB maxpb
extern PRIM *pbuf, *ospb;
#define pv ((VERT *) pbuf)      /* (points of a polyline: never at the same time) */
#define MAXPV maxpv
extern int prims(ENT *e, PRIM *p, int max);
extern int isect(PRIM *a, PRIM *b, double *out, int ext);
extern double nearest(PRIM *p, double x, double y, double *q);
extern int circ3(double *a, double *b, double *c, double *o, double *r);
extern int inarc(double a, double a0, double a1);
extern void bulge2arc(double x0, double y0, double x1, double y1, double b, PRIM *p);
extern int osnap(int mode, double *pt, double *base, int px, int py);
extern void xform(ENT *e, TR *t);
extern void tr_move(TR *t, double x, double y), tr_rot(TR *t, double x, double y, double deg);
extern void tr_scale(TR *t, double x, double y, double s), tr_mirror(TR *t, double *p, double *q);
#define OS_END 1
#define OS_MID 2
#define OS_CEN 4
#define OS_NOD 8
#define OS_QUA 16
#define OS_INT 32
#define OS_INS 64
#define OS_PER 128
#define OS_TAN 256
#define OS_NEA 512
#define OS_QUI 1024
#define OS_NON 2048

/* dxf.c */
extern int dxf_load(char *name, int merge), dxf_block(char *name, int k), dxf_save(char *name);
extern int dxf_out(char *name, int what, double *base);
#define W_ALL (-1)      /* dxf_out: the drawing; without what it does not use; what is selected; block n */
#define W_USED (-2)
#define W_SEL (-3)
extern int f_open(char *name), f_getc(void), f_create(char *name), f_close(void);
extern void f_close_r(void), rfont(char *d, char *s);
extern long f_read(char *b, int n);
extern int dwg_load(char *name);

extern uc *wmb, *wml, *wms;     /* dxf_out: the blocks, layers and styles in use */
extern int *dwbm;               /* dwg_load: its blocks, 2 * maxblk */

/* attr.c */
extern int attmode, attreq;
extern char *att_tag(ENT *e), *att_prm(ENT *e), *txtof(ENT *e);
extern ENT *att_mk(ENT *e, int type, char *val, char *tag, char *prm), *att_nth(ENT *ins, int n), *att_chg(ENT *n);
extern int att_ask(int k);
extern void att_put(ENT *ins);
extern int tx_ask(double *p, double *q, int *ju);
extern ENT *tx_make(double *p, double *q, int ju, char *s);
extern void ed_put(int i, ENT *n);
extern int getcol(char *q, int *c), getlt(char *q, int *t);

/* dim.c */
#define NDV 15          /* variables: numbers, integers, texts */
#define NDI 16
#define NDS 5
extern char *dmn[], dims_[NDS][32];
extern double dimv[];
extern int dimi[];
extern void dm_reset(void), dm_set(int i, char *s), dm_list(void), dm_free(ENT *e, ENT *o);
extern int dm_find(char *n), dm_isdef(int i), dm_var(char *n), dm_regen(ENT *e);
extern ENT *dm_new(int type, char *s);
extern int dm_stretch(ENT *e, int (*mv)(), TR *t);

/* plot.c: the lines and areas of view.c when "plotting" is on */
extern int plotting, plpen, plmask;
extern int pl_pen(int col);
extern void pl_poly(int *p, int n, int lt), pl_fill(int *p, int n);
extern int pl_wide(void);

/* hatch.c */
extern int h_max(void), h_bridge(ENT *e, int k), h_lines(ENT *e, VM *vm, void (*f)());
extern void h_quads(ENT *e, void (*f)()), h_draw(ENT *e, VM *vm, int col), h_explode(ENT *e, int shown), h_old(ENT *e, int st);
extern long labs_(long v);
extern void f_putc(int c), v_fix0(void), v_top(ENT *e);

/* the commands */
extern int tanc(PRIM *a, double *pa, PRIM *b, double *pb, double r, double *c);
extern void footof(PRIM *p, double *c, double *q);
extern int prim1(ENT *e, double *pt, PRIM *p);
extern ENT *mkarc(double cx, double cy, double r, double a0, double da);
extern ENT *mktext(double x, double y, double h, double rot, char *s, int a, int b);
extern ENT *mkpline(VERT *v, int n, int closed);
extern int flat(PRIM *p, double *o, int max, int rev);
/* draw.c edit.c cmds.c */
extern int docmd(char *name);
extern char dwgname[];
extern int quitting;
extern ui ooplev;
