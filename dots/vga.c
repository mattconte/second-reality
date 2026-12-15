/*
 * MINVBALL with -v, as DOTS/MAIN.C and ASM.ASM drew it on the VGA of
 * common/vga.c: mode 13h, the floor a gradient in the lower half, each of
 * the 512 balls a 4x3 block shaded by its depth with its shadow, 2 pixels,
 * on the floor; each frame first puts back the background (a copy of the
 * screen, bgpic) where the ball and shadow were. The arithmetic is the
 * 16 bit code's, and rand Microsoft C's.
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "graphics.h"
#include "../dis/dis.h"
#include "sin1024.h"
#include "vga.h"

static struct {
	short x, y, z;
	unsigned short old1, old2;	/* the shadow's and the ball's offset */
	short yadd;
} dot[1024];

static int dotnum;
static short rotsin, rotcos;
static short gravity, gravitybottom = 8000, gravityd = 16;
static unsigned rows[200];
static unsigned long depthtable1[128], depthtable2[128], depthtable3[128];
static unsigned char bgpic[65536];
static unsigned char pal[768], pal2[768];

static unsigned long holdrand = 1;

static int ms_rand(void)
{
	holdrand = holdrand * 214013 + 2531011;
	return holdrand >> 16 & 0x7fff;
}

static int isin(int deg)
{
	return sin1024[deg & 1023];
}

static int icos(int deg)
{
	return sin1024[(deg + 256) & 1023];
}

static void restore(unsigned di, int n)
{
	int k;

	for (k = 0; k < n; k++)
		vga_write((di + k) & 0xffff, bgpic[(di + k) & 0xffff]);
}

static void put(unsigned di, unsigned long v, int n)
{
	int k;

	for (k = 0; k < n; k++, v >>= 8)
		vga_write((di + k) & 0xffff, v & 0xff);
}

/* idiv: the quotient's low word (no quotient here overflows) */
static short idiv(long n, short d)
{
	return (short)(n / d);
}

/* ASM.ASM's drawdots */
static void drawdots(void)
{
	int k;

	for (k = 0; k < dotnum; k++) {
		long xs = (long)dot[k].x * rotsin, zc = (long)dot[k].z * rotcos;
		long xc = (long)dot[k].x * rotcos, zs = (long)dot[k].z * rotsin;
		short bp = (short)((short)(zc >> 16) - (short)(xs >> 16) + 9000);
		long s = (long)(int)((unsigned long)xc + (unsigned long)zs) >> 8;
		short x, y, ay;
		unsigned short bx;
		int u;

		s += s >> 3;
		x = idiv(s, bp) + 160;
		if ((unsigned short)x > 319 ||
		    (unsigned short)(y = idiv(0x80000, bp) + 100) > 199) {
			/* off: the ball's background back; the shadow's slot
			   gets ax, the last word of background read */
			unsigned di = dot[k].old2;

			restore(di, 4);
			restore(di + 320, 4);
			restore(di + 640, 4);
			di = dot[k].old1;
			dot[k].old1 = bgpic[(dot[k].old2 + 640) & 0xffff] |
				bgpic[(dot[k].old2 + 641) & 0xffff] << 8;
			restore(di, 2);
			continue;
		}

		/* the shadow */
		bx = rows[y] + x;
		restore(dot[k].old1, 2);
		put(bx, 87 + 87 * 256, 2);
		dot[k].old1 = bx;

		/* the ball */
		dot[k].yadd += gravity;
		ay = dot[k].y + dot[k].yadd;
		if (ay >= gravitybottom) {
			dot[k].yadd = (short)(-dot[k].yadd * gravityd) >> 4;
			ay += dot[k].yadd;
		}
		dot[k].y = ay;
		y = idiv((long)ay * 64, bp) + 100;

		restore(dot[k].old2, 4);
		restore(dot[k].old2 + 320, 4);
		restore(dot[k].old2 + 640, 4);
		if ((unsigned short)y > 199)
			continue;
		bx = rows[y] + x;
		u = ((unsigned short)bp >> 6 & ~3) / 4;
		put(bx + 1, depthtable1[u], 2);
		put(bx + 320, depthtable2[u], 4);
		put(bx + 641, depthtable3[u], 2);
		dot[k].old2 = bx;
	}
}

static void setpalette(const unsigned char *p)
{
	int c;

	vga_outp(0x3c8, 0);
	for (c = 0; c < 768; c++)
		vga_outp(0x3c9, p[c]);
}

int dots_vga(void)
{
	static const int cols[] = {
		0, 0, 0,
		4, 25, 30,
		8, 40, 45,
		16, 55, 60
	};
	static int dottaul[1024];
	int dropper, repeat;
	int frame = 0;
	int rota = -1 * 64;
	int rot = 0, rots = 0;
	int a, b, c, d, i, j = 0;
	int grav, gravd;
	int f = 0;

	dotnum = 512;
	for (a = 0; a < dotnum; a++)
		dottaul[a] = a;
	for (a = 0; a < 500; a++) {
		b = ms_rand() % dotnum;
		c = ms_rand() % dotnum;
		d = dottaul[b];
		dottaul[b] = dottaul[c];
		dottaul[c] = d;
	}
	dropper = 22000;
	for (a = 0; a < dotnum; a++) {
		dot[a].x = 0;
		dot[a].y = 2560 - dropper;
		dot[a].z = 0;
		dot[a].yadd = 0;
	}
	grav = 3;
	gravd = 13;
	gravitybottom = 8105;
	for (a = 0; a < 500; a++) {	/* scramble */
		b = ms_rand() % dotnum;
		c = ms_rand() % dotnum;
		d = dot[b].x; dot[b].x = dot[c].x; dot[c].x = d;
		d = dot[b].y; dot[b].y = dot[c].y; dot[c].y = d;
		d = dot[b].z; dot[b].z = dot[c].z; dot[c].z = d;
	}
	for (a = 0; a < 200; a++)
		rows[a] = a * 320;

	vga_setmode(0x13);
	vga_outp(0x3c8, 0);
	for (a = 0; a < 16; a++)
		for (b = 0; b < 4; b++) {
			c = 100 + a * 9;
			vga_outp(0x3c9, cols[b * 3 + 0]);
			vga_outp(0x3c9, cols[b * 3 + 1] * c / 256);
			vga_outp(0x3c9, cols[b * 3 + 2] * c / 256);
		}
	vga_outp(0x3c8, 255);
	vga_outp(0x3c9, 31);
	vga_outp(0x3c9, 0);
	vga_outp(0x3c9, 15);
	vga_outp(0x3c8, 64);
	for (a = 0; a < 100; a++) {
		c = 64 - 256 / (a + 4);
		c = c * c / 64;
		vga_outp(0x3c9, c / 4);
		vga_outp(0x3c9, c / 4);
		vga_outp(0x3c9, c / 4);
	}
	vga_outp(0x3c7, 0);
	for (a = 0; a < 768; a++)
		pal[a] = vga_inp(0x3c9);
	vga_outp(0x3c8, 0);
	for (a = 0; a < 768; a++)
		vga_outp(0x3c9, 0);
	for (a = 0; a < 100; a++)
		for (b = 0; b < 320; b++)
			vga_write((100 + a) * 320 + b, a + 64);
	for (a = 0; a < 128; a++) {
		c = a - (43 + 20) / 2;
		c = c * 3 / 4;
		c += 8;
		if (c < 0)
			c = 0;
		else if (c > 15)
			c = 15;
		c = 15 - c;
		depthtable1[a] = 0x202 + 0x04040404ul * c;
		depthtable2[a] = 0x02030302 + 0x04040404ul * c;
		depthtable3[a] = 0x202 + 0x04040404ul * c;
	}
	for (a = 0; a < 64000; a++)
		bgpic[a] = vga_read(a);
	for (b = 64; b >= 0 && !dis_exit(); b--) {
		for (c = 0; c < 768; c++) {
			a = pal[c] - b;
			pal2[c] = a < 0 ? 0 : a;
		}
		vga_frame();
		vga_frame();
		setpalette(pal2);
	}

	while (!dis_exit() && frame < 2450) {
		repeat = vga_frame();
		if (frame > 2300)
			setpalette(pal2);
		if (dis_indemo()) {
			a = dis_musplus();
			if (a > -4 && a < 0)
				break;
		}
		while (repeat--) {
			frame++;
			if (frame == 500)
				f = 0;
			i = dottaul[j];
			j++;
			j %= dotnum;
			if (frame < 500) {
				dot[i].x = isin(f * 11) * 40;
				dot[i].y = icos(f * 13) * 10 - dropper;
				dot[i].z = isin(f * 17) * 40;
				dot[i].yadd = 0;
			} else if (frame < 900) {
				dot[i].x = icos(f * 15) * 55;
				dot[i].y = dropper;
				dot[i].z = isin(f * 15) * 55;
				dot[i].yadd = -260;
			} else if (frame < 1700) {
				a = sin1024[frame & 1023] / 8;
				dot[i].x = icos(f * 66) * a;
				dot[i].y = 8000;
				dot[i].z = isin(f * 66) * a;
				dot[i].yadd = -300;
			} else if (frame < 2360) {
				dot[i].x = ms_rand() - 16384;
				dot[i].y = 8000 - ms_rand() / 2;
				dot[i].z = ms_rand() - 16384;
				dot[i].yadd = 0;
				if (frame > 1900 && !(frame & 31) && grav > 0)
					grav--;
			} else if (frame < 2400) {
				a = frame - 2360;
				for (b = 0; b < 768; b += 3) {
					c = pal[b + 0] + a * 3;
					pal2[b + 0] = c > 63 ? 63 : c;
					c = pal[b + 1] + a * 3;
					pal2[b + 1] = c > 63 ? 63 : c;
					c = pal[b + 2] + a * 4;
					pal2[b + 2] = c > 63 ? 63 : c;
				}
			} else if (frame < 2440) {
				a = frame - 2400;
				for (b = 0; b < 768; b++) {
					c = 63 - a * 2;
					pal2[b] = c < 0 ? 0 : c;
				}
			}
			if (dropper > 4000)
				dropper -= 100;
			rotcos = icos(rot) * 64;
			rotsin = isin(rot) * 64;
			rots += 2;
			if (frame > 1900) {
				rot += rota / 64;
				rota--;
			} else
				rot = isin(rots);
			f++;
			gravity = grav;
			gravityd = gravd;
		}
		drawdots();
	}
	return 0;
}
