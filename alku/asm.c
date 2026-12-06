/*
 * ALKU's assembly (TWEAK.ASM, COPPER.ASM, ASMYT.ASM) in C on the VGA of
 * common/vga.c.
 */

#include <string.h>
#include "vga.h"
#include "alku.h"

/* TWEAK.ASM: 320x400 unchained, 176 bytes (704 pixels) a line, split at
   line 368 */
void tw_opengraph(void)
{
	unsigned a;

	vga_setmode(0x13);
	vga_outpw(0x3c4, 0x0604);	/* chain4 off */
	vga_outpw(0x3c4, 0x0f02);
	for (a = 0; a < 0x10000; a++)	/* clear vmem */
		vga_write(a, 0);
	vga_outpw(0x3d4, 0x0014);	/* crtc long off */
	vga_outpw(0x3d4, 0xe317);	/* crtc byte on */
	vga_outpw(0x3d4, 0x0009);	/* 400 */
	vga_outpw(0x3d4, 0x5813);	/* 704 wide */
	vga_outpw(0x3d4, 0x7018);	/* linecompare */
	vga_outpw(0x3d4, 0x1f07);	/* 8th bit */
}

void tw_putpixel(int x, int y, int color)
{
	vga_outpw(0x3c4, 0x02 | (1 << (x & 3)) << 8);
	vga_write((x >> 2) + y * 176, color);
}

int tw_getpixel(int x, int y)
{
	vga_outpw(0x3ce, 0x04 | (x & 3) << 8);
	return vga_read(y * 176 + (x >> 2));
}

void tw_setpalette(const unsigned char *pal)
{
	int a;

	vga_outp(0x3c8, 0);
	for (a = 0; a < 768; a++)
		vga_outp(0x3c9, pal[a]);
}

/* COPPER.ASM */
volatile int frame_count;
const unsigned char *cop_pal;
int do_pal;
int cop_start;
int cop_scrl;
int cop_dofade;
unsigned char fadepal[768 * 2];	/* palette, then the fractions */
const int *cop_fadepal;		/* 8.8 steps added each retrace */

static void copper1(void)
{
	vga_outpw(0x3d4, 0x0d | (cop_start & 0xff) << 8);
	vga_outpw(0x3d4, 0x0c | (cop_start & 0xff00));
	vga_inp(0x3da);
	vga_outp(0x3c0, 0x33);
	vga_outp(0x3c0, cop_scrl);
}

static void copper2(void)
{
	int a;

	frame_count++;
	if (do_pal) {
		vga_outp(0x3c8, 0);
		for (a = 0; a < 768; a++)
			vga_outp(0x3c9, cop_pal[a]);
		do_pal = 0;
	}
}

static void copper3(void)
{
	int a;

	if (!cop_dofade)
		return;
	cop_dofade--;
	cop_pal = fadepal;
	do_pal = 1;
	for (a = 0; a < 768; a++) {
		unsigned v = (fadepal[a] << 8 | fadepal[a + 768]) +
						(cop_fadepal[a] & 0xffff);

		fadepal[a] = v >> 8;
		fadepal[a + 768] = v;
	}
}

void init_copper(void)
{
	vga_setcopper(1, copper1);
	vga_setcopper(2, copper2);
	vga_setcopper(0, copper3);
}

void close_copper(void)
{
	vga_setcopper(0, NULL);
	vga_setcopper(1, NULL);
	vga_setcopper(2, NULL);
}

/* ASMYT.ASM */

/* XOR the text's changes (offset, value pairs, a -1 pair after each of
   the 4 planes) into video memory, scrl pixels on */
void ascrolltext(int scrl, const int *text)
{
	int c;

	for (c = 0; c < 4; c++) {
		int pl = (c + scrl) & 3;
		unsigned di = (c + scrl) >> 2;

		vga_outpw(0x3c4, 0x02 | (1 << pl) << 8);
		vga_outpw(0x3ce, 0x04 | pl << 8);
		for (; text[0] != -1; text += 2)
			vga_write(text[0] + di, vga_read(text[0] + di) ^ text[1]);
		text += 2;
	}
}

/* A 4 pixel column of the landscape (640 wide, 1 byte a pixel), 150
   rows, each written to two scan lines (and cleared the two above) */
void outline(const unsigned char *src, unsigned dest)
{
	int c, y;

	for (c = 4; c > 0; c--) {
		const unsigned char *s = src + c - 1;

		vga_outpw(0x3c4, 0x02 | (1 << (c - 1)) << 8);
		vga_write(dest - 352, 0);
		vga_write(dest - 352 + 176, 0);
		for (y = 0; y < 150; y++) {
			vga_write(dest + y * 352, s[y * 640]);
			vga_write(dest + y * 352 + 176, s[y * 640]);
		}
	}
}
