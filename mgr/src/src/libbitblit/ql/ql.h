/*
 * libbitblit for the Sinclair QL (Minix/QL), mode 4 screen 512x256.
 *
 * Memory bitmaps are monochrome (1 bit per pixel), leftmost pixel in the most
 * significant bit of a byte, rows padded to 16 bits.  The screen is seen by MGR as a
 * 1 bit deep bitmap too: a group of 8 pixels is a word of the QL display, the green
 * plane byte followed by the red plane byte.  A pixel is "on" when it is set in every
 * plane selected by MGRPLANES (g, r or gr; default gr = white on black); writes go to
 * all the selected planes.  /dev/vdu gives the frame buffer (see README.md).
 *
 * Everything here works on bytes, so nothing depends on endianness or on the
 * alignment of the data.  Offsets into bitmaps are always computed as long (int is 16
 * bits on Minix/QL).
 */
#ifndef _QL_BITBLIT_H
#define _QL_BITBLIT_H

#define DATA unsigned short int

#include <mgr/bitblit.h>

#define LOGBITS 4
#define BITS 15		/* (1<<LOGBITS)-1 */

/* bytes in a row of a memory bitmap */
#define bit_linesize(wide,depth) ((((depth)*(wide)+BITS)&~BITS)>>3)
#define BIT_SIZE(m) BIT_Size(BIT_WIDE(m), BIT_HIGH(m), BIT_DEPTH(m))
#define BIT_Size(wide,high,depth) ((long)(bit_linesize(wide,depth))*(high))

/* what the screen driver keeps in BITMAP.deviceinfo (shared by sub-bitmaps) */
struct qldev {
  long stride;		/* bytes from a scan line to the next */
  int planes;		/* planes written: 1 = green, 2 = red, 3 = both */
  int fd;		/* /dev/vdu, kept open while the screen is ours */
};

/* bytes in a row of a bitmap, step between the bytes of one plane, and the byte of
 * the plane that is read */
extern long ql_stride(BITMAP *m);
extern int ql_step(BITMAP *m);

/* byte-wise helper: address of the byte that holds pixel (x,y) of the primary
 * bitmap (x, y already include x0, y0) */
extern unsigned char *ql_addr(BITMAP *m, int x, int y);

/* ops are 4 bit truth tables indexed by (src<<1)|dst */
#define QL_OPBIT(op,s,d) (((op)>>((((s)&1)<<1)|((d)&1)))&1)

extern void display_close(BITMAP *bitmap);
extern char op_invert[16];
extern int bit_debug;

#endif
