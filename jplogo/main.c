/*
 * JPLOGO, the jelly picture: the ICE KINGDOM picture (320x400) slides
 * down onto the screen, then squashes and wobbles like jelly, every line
 * zoomed sideways, until it settles. JPLOGO/JP.C with its ASM.ASM (and the
 * line zoomers DOL.C generated, ZOOM.INC) on the VGA of common/vga.c.
 * Drawn with OpenGL from the VGA's DAC and the jelly's rows and wobble
 * (present_gl, gl.c), or with -v as the VGA shows it.
 */

#include <stdio.h>
#include <string.h>
#include "dis.h"
#include "graphics.h"
#include "vga.h"
#include "jplogo.h"

extern const int sin1024[1024];

static unsigned char pic[58566];	/* _PIC.OBK (ICEKNGDM.UP) */

static unsigned char rowdata[400][186];
static unsigned char palette[768];
static unsigned char rowbuf[640];

static int framey1[201], framey2[201];
static int framey1t[800], framey2t[800];
static int lasty[400], lasts[400];

/* For OpenGL: the picture's top and bottom rows on the screen and the
   wobble, as last drawn */
static float shown[3] = { -400, 0, 0 };

static void present_gl(void)
{
	jplogo_gl_draw(vga_dac, shown[0], shown[1], shown[2]);
	swap_buffers();
}

static int word(const unsigned char *p)
{
	return (short)(p[0] | p[1] << 8);
}

/* READP.C */
static void readp(unsigned char *dest, int row, const unsigned char *src)
{
	const unsigned char *end;
	int a;

	if (row == -1) {
		memcpy(dest, src + 16, word(src + 6) * 3);
		return;
	}
	if (row >= word(src + 4))
		return;
	src += word(src + 8) * 16;
	while (row--)
		src += word(src) + 2;
	end = src + 2 + word(src);
	for (src += 2; src < end; src++) {
		if (*src & 0x80) {
			for (a = *src++ & 0x7f; a > 0; a--)
				*dest++ = *src;
		} else
			*dest++ = *src;
	}
}

/* ASM.ASM */
static void inittwk(void)
{
	unsigned a;

	vga_outp(0x3c8, 0);		/* clear palette */
	for (a = 0; a < 768; a++)
		vga_outp(0x3c9, 0);
	vga_outpw(0x3d4, 0x0009);	/* 400 rows */
	vga_outpw(0x3d4, 0x0014);	/* tweak */
	vga_outpw(0x3d4, 0xe317);
	vga_outpw(0x3c4, 0x0604);
	vga_outpw(0x3c4, 0x0f02);
	for (a = 0; a < 0x10000; a++)
		vga_write(a, 0);
}

/* (count * 2 bytes from start, as the original: 171 colors for 256) */
static void setpalarea(const unsigned char *p, int start, int count)
{
	int a;

	vga_outp(0x3c8, start);
	for (a = 0; a < count * 2 + start; a++)
		vga_outp(0x3c9, p[a]);
}

/* ASM.ASM linezoom, with what ZOOM.INC's routines (DOL.C) do: the row's
   185 pixels stretched to width (140 to 244, even) about the centre,
   black out to the zoomers' widest, the rest of the line left alone;
   width 0 blackens the line that far */
#define ZBEG	140
#define ZEND	244
#define ZLE	((160 - ZEND / 2 - 1) & ~7)
#define ZRI	((160 + ZEND / 2 + 8) & ~7)

static void linezoom(unsigned dest, const unsigned char *row, int width)
{
	int x, le, ri, c;

	if (width > 318)
		width = 318;
	width &= ~1;
	if (width && width < ZBEG)
		width = ZBEG;
	if (width > ZEND)
		width = ZEND;
	le = 160 - width / 2;
	ri = 160 + width / 2;
	c = ri - le + 1;
	for (x = ZLE; x < ZRI; x++) {
		int v = 0;

		if (width && x >= le && x <= ri)
			v = row[((x - le) * 185 + c / 2) / c];
		vga_outpw(0x3c4, 0x02 | 0x100 << (x & 3));
		vga_write((dest + x / 4) & 0xffff, v);
	}
}

static void scrolly(int y)
{
	int a = y * 80;

	vga_outpw(0x3d4, 0x0d | (a & 0xff) << 8);
	vga_outpw(0x3d4, 0x0c | (a & 0xff00));
}

static void doit(void)
{
	int frame = 0;
	int a, b, c, y, xsc, y1 = 0, y2 = 0;

	while (!dis_exit() && dis_musplus() < 4)
		vga_poll();
	while (!dis_exit() && frame < 700) {
		c = vga_frame();
		frame += c;
		if (frame <= 511) {
			y1 = framey1t[frame] / 16;
			y2 = framey2t[frame] / 16;
		}
		xsc = (400 - (y2 - y1)) / 8;
		if (frame <= 511) {
			shown[0] = framey1t[frame] / 16.0f;
			shown[1] = framey2t[frame] / 16.0f;
			shown[2] = (400 - (shown[1] - shown[0])) / 8;
		}
		for (y = 0; y < 400; y++) {
			if (y < y1 || y >= y2)
				linezoom(y * 80, NULL, 0);
			else {
				b = (y - y1) * 400 / (y2 - y1);
				a = 184 + (sin1024[b * 32 / 25] * xsc + 32) / 64;
				a &= ~1;
				if (lasty[y] != b || lasts[y] != a) {
					linezoom(y * 80, rowdata[b], a);
					lasty[y] = b;
					lasts[y] = a;
				}
			}
		}
	}
}

static int load(const char *name, void *buf, size_t size)
{
	FILE *f = fopen(name, "rb");
	size_t n = 0;

	if (f) {
		n = fread(buf, 1, size, f);
		fclose(f);
	}
	if (n != size) {
		fprintf(stderr, "jplogo: can't read %s\n", name);
		return -1;
	}
	return 0;
}

int main(int argc, char **argv)
{
	int frame, halt = 0;
	int a = 0, b, c, d, y, la, y1, y2, y1a, y2a, mika;

	if (load("pic.bin", pic, sizeof pic) < 0)
		return 1;
	if (init_graphics("Jplogo", argc, argv) < 0) {
		fprintf(stderr, "Can't init graphics\n");
		return 1;
	}
	dis_partstart();
	/* in the demo, after 3DSINFLD; the jelly waits for the +++ at 97 */
	dis_music(1, 96, 56);

	/* the bounce, in the original's 16-bit ints */
	y1 = 0; y1a = 500;
	y2 = 399 * 16; y2a = 500;
	mika = 1;
	for (frame = 0; frame < 200; frame++) {
		if (!halt) {
			y1 = (short)(y1 + y1a);
			y2 = (short)(y2 + y2a);
			y2a = (short)(y2a + 16);
			if (y2 > 400 * 16) {
				y2 = (short)(y2 - y2a);
				y2a = (short)(-y2a * mika / 8);
				if (mika < 4)
					mika += 3;
			}
			y1a = (short)(y1a + 16);
			la = a;
			a = (short)((y2 - y1) - 400 * 16);
			if ((a & 0x8000) ^ (la & 0x8000))
				y1a = (short)(y1a * 7 / 8);
			y1a = (short)(y1a + a / 8);
			y2a = (short)(y2a - a / 8);
		}
		if (frame > 90) {
			if (y2 >= 399 * 16) {
				y2 = 400 * 16;
				halt = 1;
			} else
				y2a = 8;
			y1 = (short)(y2 - 400 * 16);
		}
		framey1[frame] = y1;
		framey2[frame] = y2;
	}
	framey1[200] = framey1[199];
	framey2[200] = framey2[199];
	for (a = 0; a < 800; a++) {
		b = a / 4;
		c = a & 3;
		d = 3 - c;
		if (b > 199)
			b = 199;
		framey1t[a] = (short)((framey1[b] * d + framey1[b + 1] * c) / 3);
		framey2t[a] = (short)((framey2[b] * d + framey2[b + 1] * c) / 3);
	}

	vga_setmode(0x13);
	inittwk();
	vga_outp(0x3c0, 0x11);		/* black border */
	vga_outp(0x3c0, 255);
	vga_outp(0x3c0, 0x20);

	readp(palette, -1, pic);
	palette[64 * 3 + 0] = 0;
	palette[64 * 3 + 1] = 0;
	palette[64 * 3 + 2] = 0;
	for (y = 0; y < 400; y++) {
		readp(rowbuf, y, pic);
		memcpy(rowdata[y], rowbuf + 70, 184);
		rowdata[y][184] = 65;
	}
	setpalarea(palette, 0, 256);
	for (a = 0; a < 400; a++)
		for (b = 0; b < 184; b++)
			if (rowdata[a][b] == 0)
				rowdata[a][b] = 64;
	if (!vga_look()) {
		jplogo_gl_init((const unsigned char (*)[186])rowdata);
		vga_set_present(present_gl);
	}

	for (y = 0; y < 400; y++)
		lasty[y] = lasts[y] = -1;
	vga_frame();
	scrolly(400);
	vga_frame();
	for (y = 0; y < 400; y++)
		linezoom(y * 80, rowdata[y], 184);
	a = 64;
	y = 400 * 64;
	while (y > 0 && !dis_exit()) {
		y -= a;
		a += 6;
		if (y < 0)
			y = 0;
		scrolly(y / 64);
		shown[0] = -y / 64.0f;
		shown[1] = 400 - y / 64.0f;
		vga_frame();
	}
	vga_frame();
	doit();
	vga_set_present(NULL);
	return 0;
}
