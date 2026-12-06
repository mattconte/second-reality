/*
 * DDSTARS, the hidden part (U2 U): stars fly out of the middle of the
 * top half of a 320x400 16 color screen, mirrored below 32 frames late,
 * leaving trails, and two texts rise into the horizon between them; it
 * runs until a key. DDSTARS/KOE.ASM with STARS.ASM (the released exe is
 * built from them) on the VGA of common/vga.c.
 *
 * The stars are drawn into a ring of 64 two plane 320x100 buffers in EMS
 * that are never cleared, so each holds the stars of every 64th frame:
 * that makes the trails. sbu[] is the EMS. textpic.bin is TEXTS.16
 * (_TEXTPIC.OBK). Drawn with OpenGL from the VGA's DAC, the stars added
 * and the texts' rows (present_gl, gl.c), or with -v as the VGA shows it.
 */

#include <stdio.h>
#include <string.h>
#include "dis.h"
#include "graphics.h"
#include "vga.h"
#include "ddstars.h"

#define STARS	512
#define STARS2	1024

static unsigned char textpic[16064];
static unsigned char sbu[128][8192];	/* 32 EMS pages of 2 buffers */

static unsigned starvram = 0;		/* the page drawn to: 0 or 0x4000 */
static unsigned es;			/* (ES: the page risetext writes) */
static int emmpage4, starlimit, startxtopen, startxtclose, startxtp0;
static int starframe, starpalfade;

static int rows1[200];
static short star[STARS2][4];
static int muldivx[256], muldivy[256];

static unsigned seed = 0;

/* For OpenGL: the buffers and text drawn this frame (top, bottom, the
   text's first row, risetext's ax) and those shown, the page drawn last
   frame */
static int gl;
static int drawn[4] = { -1, -1, 0, 0 }, shown[4] = { -1, -1, 0, 0 };
static int textrow, textax;

static void present_gl(void)
{
	ddstars_gl_draw(vga_dac, shown[0], shown[1], shown[2], shown[3]);
	swap_buffers();
}

static int random16(void)
{
	unsigned long long p = (unsigned long long)0x343fd * seed;

	seed = (unsigned)p + 0x269ec3;
	return (int)(p >> 32) & 0xffff;
}

static void starrandom(short *s)
{
	s[1] = (short)((random16() & 1023) - 512);
	s[2] = (short)((random16() & 1023) - 512);
}

static void init_stars(void)
{
	int a, i;
	unsigned bp;

	vga_setmode(0x0d);			/* (mov ax,13: 0x0d) */
	vga_inp(0x3da);
	for (a = 0; a < 16; a++) {
		vga_outp(0x3c0, a);
		vga_outp(0x3c0, a);
	}
	vga_outp(0x3c0, 0x20);
	vga_outp(0x3d4, 9);			/* 400 lines */
	vga_outp(0x3d5, vga_inp(0x3d5) & 127);
	for (a = 0; a < 0x10000; a++)
		vga_write(a, 0);

	memset(sbu, 0, sizeof sbu);		/* clearsbu */
	for (a = 0; a < 200; a++)
		rows1[a] = a * 320 / 8;
	for (i = 0, a = STARS2; a > 0; a--, i++) {
		star[i][0] = (a - 1) & 0xff;
		starrandom(star[i]);
		star[i][3] = 0;
	}
	for (a = 0, bp = 150; a < 256; a++, bp += 4)
		muldivy[a] = (108u << 16) / bp >> 1;
	for (a = 0, bp = 150; a < 256; a++, bp += 4)
		muldivx[a] = (144u << 16) / bp >> 1;

	starlimit = STARS;
	starpalfade = 0;
	startxtopen = -9999;
	startxtclose = 10000;
}

/* the next buffer (ES), and the one 17 on (FS) */
static unsigned char *starfetch0(void)
{
	emmpage4 = (emmpage4 + 1) & 63;
	return sbu[emmpage4];
}

/* (shld dx,ax,2 of the 32 bit product) */
static unsigned project(int a, int b)
{
	return (unsigned)((a * b) >> 14) & 0xffff;
}

static void staradd(unsigned char *e, unsigned char *f, int n, int dec)
{
	static float pos[STARS2 * 3];
	int bp, i, np = 0;

	if (starlimit) {
		starlimit -= dec;
		if (starlimit < 0)
			starlimit &= 0xffff;
	}
	for (bp = n, i = 0; bp > 0; bp--, i++) {
		short *s = star[i];
		int z = s[0] & 0xff;
		unsigned y, x, o;
		int m, c;

		s[0] = (s[0] & ~0xff) | ((z - 2) & 0xff);
		if (z < 2) {
			starrandom(s);
			continue;
		}
		z -= 2;
		if (bp < starlimit)
			continue;
		y = (project(s[2], muldivy[z]) + 100) & 0xffff;
		if (y > 99)
			continue;
		x = (project(s[1], muldivx[z]) + 160) & 0xffff;
		if (x > 319)
			continue;
		o = rows1[y] + (x >> 3);
		m = 0x80 >> (x & 7);
		c = z >= 180 ? 1 : z >= 110 ? 2 : 3;
		if (gl) {
			pos[np * 3 + 0] = s[1] * muldivx[z] / 16384.0f + 160;
			pos[np * 3 + 1] = s[2] * muldivy[z] / 16384.0f + 100;
			pos[np * 3 + 2] = c;
			np++;
		}
		if (c & 1) {
			e[o] |= m;
			if (f)
				f[o] |= m;
		}
		if (c & 2) {
			e[o + 4096] |= m;
			if (f)
				f[o + 4096] |= m;
		}
	}
	if (gl)
		ddstars_gl_stars((int)((e - sbu[0]) / 8192),
			f ? (int)((f - sbu[0]) / 8192) : -1, pos, np);
}

static void zero40(unsigned di, int n)
{
	int a;

	vga_outpw(0x3c4, 0x0f02);
	for (a = 0; a < n; a++)
		vga_write(es + di + a, 0);
}

static void risetext(void)
{
	int ax = startxtopen, dx = startxtclose, cx, a;
	unsigned di;
	const unsigned char *si;

	if (ax < 99)
		startxtopen = ++ax;
	if (dx > 0)
		startxtclose = --dx;
	if (dx < ax)
		ax = dx;
	textax = 0;
	if (ax <= 0)
		return;
	if (ax <= 1)
		ax = 2;
	textrow = startxtp0 / 80;
	textax = ax;
	di = 80 * (150 - ax);
	si = textpic + 0x40 + startxtp0;
	cx = ax - 1;

	di -= 40;
	zero40(di, 40);
	di += 80;
	if (--cx == 0) {
		zero40(di, 80);
		return;
	}
	zero40(di, 40);
	di += 80;
	if (--cx == 0)
		return;
	if (--cx != 0) {
		vga_outpw(0x3ce, 0x0400);	/* set plane 2, reset 3 */
		vga_outpw(0x3ce, 0x0c01);
		for (;;) {
			vga_outpw(0x3c4, 0x0d02);
			for (a = 0; a < 40; a++)
				vga_write(es + di + a, si[a]);
			si += 40;
			vga_outpw(0x3c4, 0x0e02);
			for (a = 0; a < 40; a++)
				vga_write(es + di + a, si[a]);
			si += 40;
			di += 80;
			if (--cx == 0)
				break;
		}
	}
	vga_outpw(0x3ce, 0x0001);
	zero40(di, 40);
}

/* rows of the buffer's two planes to the screen, every other line */
static void copyrows(const unsigned char *b, unsigned di, int si, int step)
{
	int y, x, p;

	for (p = 0; p < 2; p++) {
		vga_outpw(0x3c4, 0x02 | 0x100 << p);
		for (y = 0; y < 100; y++)
			for (x = 0; x < 40; x++)
				vga_write(starvram + di + y * 80 + x,
					b[p * 4096 + si + y * step + x]);
	}
}

static void setpal(void)
{
	static const unsigned char lo[12] = {
		0, 0, 0,  10, 20, 35,  20, 30, 45,  30, 40, 60
	};
	static const int hi[9] = {
		25 * 70 / 100, 31 * 70 / 100, 38 * 70 / 100,
		45 * 56 / 100, 58 * 56 / 100, 69 * 56 / 100,
		67 * 64 / 100, 84 * 64 / 100, 99 * 64 / 100
	};
	int bl, a;

	bl = ++starpalfade << 3;
	if (bl > 255)
		bl = 255;
	vga_outp(0x3c8, 0);
	for (a = 0; a < 3; a++)
		vga_outp(0x3c9, 0);
	for (a = 0; a < 9; a++)
		vga_outp(0x3c9, hi[a] * bl >> 8);
	for (a = 0; a < 12; a++)
		vga_outp(0x3c9, lo[a]);
}

static void do_stars(void)
{
	unsigned char *e;

	do {
		/* show the page drawn last time, draw to the other */
		if (starvram != 0) {
			starvram = 0;
			vga_outpw(0x3d4, 0x400c);
		} else {
			starvram = 0x4000;
			vga_outpw(0x3d4, 0x000c);
		}
		memcpy(shown, drawn, sizeof shown);
		vga_frame();

		if (starpalfade <= 32)
			setpal();
		starframe++;
		if (starframe == 1200) {
			startxtp0 = 80;
			startxtopen = -256;
			startxtclose = 1500;
		}
		if (starframe == 3200) {
			startxtp0 = 101 * 80;
			startxtopen = -256;
			startxtclose = 1500;
		}
		if (starframe == 1500)
			starlimit = STARS2;
		risetext();

		e = starfetch0();
		if (starframe > 1200)
			staradd(e, sbu[(emmpage4 + 17) & 63], STARS2, 4);
		else if (starframe <= 900)
			staradd(e, NULL, STARS, 1);

		es = starvram;
		copyrows(e, 0, 0, 40);
		copyrows(sbu[(emmpage4 + 32) & 63], 200 * 40, 99 * 40, -40);
		drawn[0] = emmpage4;
		drawn[1] = (emmpage4 + 32) & 63;
		drawn[2] = textrow;
		drawn[3] = textax;
	} while (!dis_exit());
}

int main(int argc, char **argv)
{
	FILE *f;
	int a;

	f = fopen("textpic.bin", "rb");
	if (!f || fread(textpic, 1, sizeof textpic, f) != sizeof textpic) {
		fprintf(stderr, "ddstars: can't read textpic.bin\n");
		return 1;
	}
	fclose(f);
	if (init_graphics("Ddstars", argc, argv) < 0) {
		fprintf(stderr, "Can't init graphics\n");
		return 1;
	}

	dis_partstart();
	/* U2 U restarts Skaven's tune at order 70 for it */
	dis_music(0, 70, 0);

	/* resetmode13 */
	vga_setmode(0x0d);
	vga_inp(0x3da);
	for (a = 0; a < 16; a++) {
		vga_outp(0x3c0, a);
		vga_outp(0x3c0, a);
	}
	vga_outp(0x3c0, 0x11);
	vga_outp(0x3c0, 255);
	vga_outp(0x3c0, 32);
	vga_outp(0x3c8, 0);
	for (a = 0; a < 768; a++)
		vga_outp(0x3c9, 0);

	init_stars();
	gl = !vga_look();
	if (gl) {
		static unsigned char text[200][320];
		int x, y;

		for (y = 0; y < 200; y++)
			for (x = 0; x < 320; x++) {
				const unsigned char *r = textpic + 0x40 + y * 80;
				int m = 0x80 >> (x & 7);

				text[y][x] = !!(r[x / 8] & m) |
						!!(r[40 + x / 8] & m) << 1;
			}
		ddstars_gl_init(&text[0][0]);
		vga_set_present(present_gl);
	}
	for (a = 0; a < 100; a++)
		staradd(starfetch0(), NULL, STARS, 1);
	do_stars();
	vga_set_present(NULL);
	return 0;
}
