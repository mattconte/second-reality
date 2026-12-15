/*
 * LNS&ZOOM with -v, as LENS/MAIN.C and ASM.ASM drew it on the VGA of
 * common/vga.c. Mode 13h: the picture comes in down strips from the middle
 * (part1), then the lens bounces over it (part2), drawn row by row from its
 * tables (lensex1-4: pixels moved and shaded into the palette's three
 * tinted copies, lensex4 the background put back around it). Then a 400
 * line tweak mode with 4 lines a row (part3): the picture turned and zoomed
 * at 160x100, pixels in pairs. The paths are the ones the original
 * recorded (lensexp), the data LENS.EX0-4, EXB and EXP. The picture
 * (lensexb) is the released demo's, taken from LNS&ZOOM.EXE in SECOND.EXE:
 * the source release's LENS.EXB (and MAIN/DATA's LNS&ZOOM.EXE) predate the
 * pentagram on the forehead.
 */

#include <stdio.h>
#include <string.h>
#include "graphics.h"
#include "../dis/dis.h"
#include "vga.h"

static unsigned char lensex0[215], lensex1[19588], lensex2[6860],
	lensex3[1538], lensex4[6252], lensexb[64784];
static short lensexp[18864 / 2];
static unsigned char back[65536];	/* the picture, then 1536 bytes */
static unsigned char rotpic[65536], *rotpic90 = back;
static unsigned char fade[16000], fade2[20000];
static unsigned char palette[768];
static int lenswid, lenshig, lensxs, lensys;
static const short *pathdata1, *pathdata2;

static int load(const char *name, void *buf, size_t size)
{
	FILE *f = fopen(name, "rb");
	size_t n = 0;

	if (f) {
		n = fread(buf, 1, size, f);
		fclose(f);
	}
	if (n != size) {
		fprintf(stderr, "lens: can't read %s\n", name);
		return -1;
	}
	return 0;
}

/* a word of a lens table, at a byte offset in its segment */
static unsigned w(const unsigned char *l, size_t size, unsigned offset)
{
	offset &= 0xffff;
	if (offset + 1 >= size)
		return 0;
	return l[offset] | l[offset + 1] << 8;
}
#define W(l, o) w(l, sizeof l, o)

static int waitb(void)
{
	return vga_frame();
}

static void setpalarea(const unsigned char *p, int start, int n)
{
	int a;

	vga_outp(0x3c8, start);
	for (a = 0; a < n * 3; a++)
		vga_outp(0x3c9, p[a]);
}

/* dorow: a row of pixels, each from the picture at its own offset, the
   palette copy added (or'd); rows of under 4 are left */
static void dorow(unsigned u, int y, int mask)
{
	unsigned si = W(lensex1, y * 4), di, bp;
	int cx = (short)W(lensex1, y * 4 + 2), j;

	if (cx < 4)
		return;
	di = (u + W(lensex1, si)) & 0xffff;
	si += 2;
	for (bp = di, j = 0; j < cx; j++)
		vga_write(bp + j, back[(W(lensex1, si + j * 2) + di) & 0xffff] |
									mask);
}

/* dorow2: pairs of (to, from) offsets */
static void dorow2(const unsigned char *l, size_t size, unsigned u, int y,
								int mask)
{
	unsigned si = w(l, size, y * 4), di, bp;
	int cx = w(l, size, y * 4 + 2);

	if (!cx)
		return;
	di = (u + w(l, size, si)) & 0xffff;
	for (bp = si + 2; cx; cx--, bp += 4)
		vga_write(w(l, size, bp) + di,
			  back[(w(l, size, bp + 2) + di) & 0xffff] | mask);
}

/* dorow3: the picture put back at the offsets */
static void dorow3(unsigned u, int y)
{
	unsigned si = W(lensex4, y * 4), di;
	int cx = W(lensex4, y * 4 + 2);

	if (!cx)
		return;
	di = (u + W(lensex4, si)) & 0xffff;
	for (si += 2; cx; cx--, si += 2) {
		unsigned bx = (W(lensex4, si) + di) & 0xffff;

		vga_write(bx, back[bx]);
	}
}

static void drawlens(int x0, int y0)
{
	int y, ys, ye;
	long u1, u2;

	u1 = (x0 - lensxs) + (long)(y0 - lensys) * 320L;
	u2 = (x0 - lensxs) + (long)(y0 + lensys - 1) * 320L;
	ys = lenshig / 2;
	ye = lenshig - 1;
	for (y = 0; y < ys; y++) {
		if (u1 >= 0 && u1 <= 64000) {
			dorow((unsigned)u1, y, 0x40);
			dorow2(lensex2, sizeof lensex2, (unsigned)u1, y, 0x80);
			dorow2(lensex3, sizeof lensex3, (unsigned)u1, y, 0xc0);
			dorow3((unsigned)u1, y);
		}
		u1 += 320;
		if (u2 >= 0 && u2 <= 64000) {
			dorow((unsigned)u2, ye - y, 0x40);
			dorow2(lensex2, sizeof lensex2, (unsigned)u2, ye - y, 0x80);
			dorow2(lensex3, sizeof lensex3, (unsigned)u2, ye - y, 0xc0);
			dorow3((unsigned)u2, ye - y);
		}
		u2 -= 320;
	}
}

/* rotate: 100 rows of 160 pixel pairs from the 256x256 picture, stepped
   in 8.16 fixed point (rotpic90 when the steps are more across than
   down, so the steps across stay small), the pairs in planes 0-1 and 2-3 */
static void rotate(int x, int y, int xa, int ya)
{
	int32_t xpos = (int32_t)((uint32_t)(unsigned short)x << 16);
	int32_t ypos = (int32_t)((uint32_t)(unsigned short)y << 16);
	int32_t xadd = (int32_t)xa * 64, yadd = (int32_t)ya * 64;
	const unsigned char *pic = rotpic;
	unsigned short off[160], si = 0, di = 0;
	unsigned char al = 0, ah = 0, bl, bh;
	unsigned short cx, dx;
	int k, row, b;

	if ((xadd < 0 ? -xadd : xadd) > (yadd < 0 ? -yadd : yadd)) {
		int32_t t;

		pic = rotpic90;
		t = xadd;
		xadd = -yadd;
		yadd = t;
		t = xpos;
		xpos = -ypos;
		ypos = t;
	}

	/* along the row: x += yadd, y -= xadd (24 bits) */
	cx = (unsigned short)yadd;
	bl = (unsigned char)(yadd >> 16);
	{
		uint32_t nx = -(uint32_t)xadd;

		dx = (unsigned short)nx;
		bh = (unsigned char)(nx >> 16);
	}
	for (k = 0; k < 160; k++) {
		unsigned s = si + cx, d = di + dx;

		al += bl + (s >> 16);
		ah += bh + (d >> 16);
		si = s;
		di = d;
		off[k] = ah << 8 | al;
	}

	/* the aspect ratio, down the rows */
	xadd = (int32_t)((uint32_t)xadd * 307) >> 8;
	yadd = (int32_t)((uint32_t)yadd * 307) >> 8;

	for (row = 0; row < 100; row++) {
		unsigned short base;

		ypos += yadd;
		xpos += xadd;
		base = ((uint32_t)ypos >> 16 & 0xff) << 8 |
						((uint32_t)xpos >> 16 & 0xff);
		vga_outpw(0x3c4, 0x0302);
		for (b = 0; b < 80; b++)
			vga_write(row * 80 + b,
				  pic[(unsigned short)(base + off[b * 2])]);
		vga_outpw(0x3c4, 0x0c02);
		for (b = 0; b < 80; b++)
			vga_write(row * 80 + b,
				  pic[(unsigned short)(base + off[b * 2 + 1])]);
	}
}

static void inittwk(void)
{
	int a;

	vga_outp(0x3c8, 0);
	for (a = 0; a < 768; a++)
		vga_outp(0x3c9, 0);
	vga_outpw(0x3d4, 0x0009);	/* 400 rows */
	vga_outpw(0x3d4, 0x0014);	/* tweak */
	vga_outpw(0x3d4, 0xe317);
	vga_outpw(0x3c4, 0x0604);
	vga_outpw(0x3c4, 0x0f02);
	for (a = 0; a < 0x10000; a++)
		vga_write(a, 0);
	vga_outp(0x3d4, 9);		/* 4 times vertically */
	vga_outp(0x3d5, (vga_inp(0x3d5) & ~31) | 3);
}

static void part1(void)
{
	static short firfade1[200], firfade2[200], firfade1a[200], firfade2a[200];
	int a, b, c, y, frame = 0;

	for (b = 0; b < 200; b++) {
		a = b;
		firfade1a[b] = (19 + a / 5 + 4) & ~7;
		firfade2a[b] = (-(19 + (199 - a) / 5 + 4)) & ~7;
		firfade1[b] = 170 * 64 + (100 - b) * 50;
		firfade2[b] = 170 * 64 + (100 - b) * 50;
	}
	if (dis_musplus() > -30)
		while (!dis_exit() && dis_musplus() < -6)
			vga_poll();
	vga_frame();
	dis_setmframe(0);
	while (!dis_exit() && frame < 300) {
		if (frame < 80) {
			for (c = 0; c < 6; c++) {
				for (y = 0; y < 200; y++) {
					/* x may run off the row (16 bits) */
					unsigned o;

					o = (y * 320 + (firfade1[y] >> 6)) & 0xffff;
					vga_write(o, back[o]);
					o = (y * 320 + (firfade2[y] >> 6)) & 0xffff;
					vga_write(o, back[o]);
					firfade1[y] += firfade1a[y];
					firfade2[y] += firfade2a[y];
				}
			}
		}
		frame += waitb();
	}
}

static void part2(void)
{
	int a, frame = 0, uframe = 0;

	while (!dis_exit() && uframe < 715) {
		if (uframe < 96) {
			a = (uframe - 32) / 2;
			if (a < 0)
				a = 0;
			setpalarea(fade2 + a * 3 * 192, 64, 192);
		}
		drawlens(pathdata1[frame * 2 + 0], pathdata1[frame * 2 + 1]);
		a = waitb();
		uframe += a;
		if (a > 3)
			a = 3;
		frame += a;
	}
	while (!dis_exit() && uframe < 720)
		uframe += waitb();
}

/* (The original also left when the music came within 4 rows of the +++
   at order 61; the demo ends the part at order 62, as it does the GL
   one, which leaves that out) */
static void part3(void)
{
	int a, x, y, frame = 0;

	for (x = 0; x < 256; x++)
		for (y = 0; y < 256; y++)
			rotpic90[x + y * 256] = rotpic[y + (255 - x) * 256];
	waitb();
	setpalarea(fade + 64 * 64 * 3, 0, 64);
	inittwk();
	while (!dis_exit() && frame < 2000) {
		rotate(pathdata2[frame * 4 + 0], pathdata2[frame * 4 + 1],
		       pathdata2[frame * 4 + 2], pathdata2[frame * 4 + 3]);
		frame += waitb();
		if (frame > 2000 - 128) {
			a = (frame - (2000 - 128)) / 2;
			if (a > 63)
				a = 63;
			setpalarea(fade + a * 64 * 3, 0, 64);
		}
		if (frame < 16)
			setpalarea(fade + (64 + frame) * 64 * 3, 0, 64);
	}
	memset(palette, 63, sizeof palette);
	setpalarea(palette, 0, 256);
}

int lens_vga(void)
{
	const unsigned char *cp;
	unsigned char *dp;
	int a, b, c, i, r, g, x, y;

	if (load("lensex0.bin", lensex0, sizeof lensex0) < 0 ||
	    load("lensex1.bin", lensex1, sizeof lensex1) < 0 ||
	    load("lensex2.bin", lensex2, sizeof lensex2) < 0 ||
	    load("lensex3.bin", lensex3, sizeof lensex3) < 0 ||
	    load("lensex4.bin", lensex4, sizeof lensex4) < 0 ||
	    load("lensexb.bin", lensexb, sizeof lensexb) < 0 ||
	    load("lensexp.bin", lensexp, sizeof lensexp) < 0)
		return 1;

	vga_setmode(0x13);
	vga_outp(0x3c8, 0);
	for (a = 0; a < 768; a++)
		vga_outp(0x3c9, 0);
	/* little endian words: 0, pathdata2's offset, the paths */
	pathdata1 = lensexp + 2;
	pathdata2 = lensexp + 2 + lensexp[1];
	memcpy(palette, lensexb + 16, 768);
	memcpy(back, lensexb + 784, 64000);
	memcpy(back + 64000, back + 64000 - 1536, 1536);
	lenswid = (short)(lensex0[0] | lensex0[1] << 8);
	lenshig = (short)(lensex0[2] | lensex0[3] << 8);
	cp = lensex0 + 4;
	lensxs = lenswid / 2;
	lensys = lenshig / 2;
	for (i = 1; i < 4; i++) {
		r = (signed char)*cp++;
		g = (signed char)*cp++;
		b = (signed char)*cp++;
		for (a = 0; a < 64 * 3; a += 3) {
			c = r + palette[a + 0];
			palette[a + i * 64 * 3 + 0] = c > 63 ? 63 : c;
			c = g + palette[a + 1];
			palette[a + i * 64 * 3 + 1] = c > 63 ? 63 : c;
			c = b + palette[a + 2];
			palette[a + i * 64 * 3 + 2] = c > 63 ? 63 : c;
		}
	}
	dp = fade;
	for (x = 0; x < 64; x++)
		for (y = 0; y < 64 * 3; y++)
			*dp++ = (palette[y] * (63 - x) + x * 63) / 63;
	for (x = 0; x < 16; x++)
		for (y = 0; y < 64 * 3; y++) {
			a = palette[y] + (15 - x) * 5;
			*dp++ = a > 63 ? 63 : a;
		}
	dp = fade2;
	for (x = 0; x < 32; x++)
		for (y = 64 * 3; y < 256 * 3; y++) {
			a = y % (64 * 3);
			*dp++ = palette[y] - palette[a] * (31 - x) / 31;
		}
	for (x = 0; x < 256; x++)
		for (y = 0; y < 256; y++) {
			a = y * 10 / 11 - 36 / 2;
			if (a < 0 || a > 199)
				a = 0;
			rotpic[x + y * 256] = back[x + 32 + a * 320];
		}

	waitb();
	setpalarea(palette, 0, 256);

	if (!dis_exit())
		part1();
	while (!dis_exit() && dis_musplus() < -20)
		vga_poll();
	vga_frame();
	if (!dis_exit())
		part2();
	if (!dis_exit())
		part3();
	return 0;
}
