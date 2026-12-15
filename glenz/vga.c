/*
 * GLENZ with -v, after the title closes (zoomer2), as GLENZ/MAIN.C drew it
 * on the VGA of common/vga.c: mode 13h, the plate (FC.UH, fc.bin) bouncing
 * in, then the two glenz vector objects over it. VEC.ASM rotates and
 * projects them and sets the colors of the faces turned to the viewer
 * (demo_glz: each face gets 16 colors of its own while it shows, its
 * shade over the plate's 16); NEW.ASM's "transparent new copper" scan
 * converts all the faces' edges into a list of color changes along the
 * screen, each edge xoring its face's color in, and draws only where that
 * list differs from the last frame's, the color or'd onto the background
 * picture. The arithmetic is the original's 16 and 32 bit code.
 */

#include <stdio.h>
#include <string.h>
#include "graphics.h"
#include "../dis/dis.h"
#include "sin1024.h"
#include "vga.h"
#include "vec.h"

static unsigned char fc[64784];		/* FC.UH: header, palette, picture */
static unsigned char bgpic[65536];
static unsigned char backpal[16 * 3], pal[768], tmppal[768];
static int lightshift;
static int frame, repeat;

/* VEC.ASM */

static int mtr[9];
static int32_t madd[3];

static void setmatrix(const int *m, int32_t x, int32_t y, int32_t z)
{
	int i;

	for (i = 0; i < 9; i++)
		mtr[i] = (short)m[i];
	madd[0] = x;
	madd[1] = y;
	madd[2] = z;
}

/* point lists: a count, then x, y, z (32 bits) */
static void rotlist(int32_t *dest, const int32_t *src)
{
	int n = src[0], i, k;

	dest[0] = n;
	for (i = 0; i < n; i++) {
		const int32_t *s = src + 1 + i * 3;

		for (k = 0; k < 3; k++) {
			int64_t v = (int64_t)mtr[k * 3] * s[0] +
				    (int64_t)mtr[k * 3 + 1] * s[1] +
				    (int64_t)mtr[k * 3 + 2] * s[2];

			dest[1 + i * 3 + k] = (int32_t)(v >> 15) + madd[k];
		}
	}
}

static void cliplist(int32_t *p)
{
	int i;

	for (i = 0; i < p[0]; i++)
		if (p[1 + i * 3 + 1] >= 1500)
			p[1 + i * 3 + 1] = 1500;
}

/* projected: x, y (16 bits) */
static short proj[64][2];

static void projlist(const int32_t *src)
{
	int i;

	for (i = 0; i < src[0]; i++) {
		const int32_t *s = src + 1 + i * 3;
		int32_t z = s[2] < 128 ? 128 : s[2];

		proj[i][1] = (short)((int64_t)s[1] * 213 / z) + 130;
		proj[i][0] = (short)((int64_t)s[0] * 256 / z) + 160;
	}
}

static unsigned char rolcol[256], rolused[256];

/* demo_glz: hidden faces get 4 or 0 (by bit 1 of their color) and free
   their colors; a face turned to the viewer gets the next free 16 (from
   16 on) and its shade by the size of its normal, blue faces (bit 1) or
   grey, over the plate's 16 colors */
static void demo_glz(int32_t normal, unsigned short *color)
{
	unsigned c = *color & 0xff;
	int ax, i, bp;
	unsigned char r, g, b;

	if (normal < 0) {
		rolused[rolcol[c]] = 0;
		rolcol[c] = 0;
		*color = (*color & 0xff00) | ((c >> 1 & 1) << 2);
		return;
	}
	if (lightshift != 9) {
		unsigned short ax1 = (uint32_t)normal >> 8;
		unsigned short ax2 = ax1 >> 1 | ((uint32_t)normal >> 16 & 1) << 15;

		ax = (short)(ax1 + ax2);
		r = lightshift;
	} else {
		ax = (short)((uint32_t)normal >> 7);
		r = 7;
	}
	if (ax < 0)
		ax = 0;
	if (ax > 63)
		ax = 63;
	if (!rolcol[c]) {
		for (bp = 2, i = 0; i < 15 && rolused[bp]; i++)
			bp += 2;
		rolcol[c] = bp;
		rolused[bp] = 1;
	}
	vga_outp(0x3c8, (unsigned char)(rolcol[c] << 3));
	if (*color & 2) {
		b = ax;
		g = ax >> 1;
		/* (red is what was left in the register: 7, or lightshift) */
	} else
		r = g = b = ax;
	*color = (*color & 0xff00) | (unsigned char)(rolcol[c] << 3);
	for (i = 0; i < 16; i++) {
		int cr = r + (backpal[i * 3 + 0] >> 2);
		int cg = g + (backpal[i * 3 + 1] >> 2);
		int cb = b + (backpal[i * 3 + 2] >> 2);

		vga_outp(0x3c9, (unsigned char)cr > 63 ? 63 : (unsigned char)cr);
		vga_outp(0x3c9, (unsigned char)cg > 63 ? 63 : (unsigned char)cg);
		vga_outp(0x3c9, (unsigned char)cb > 63 ? 63 : (unsigned char)cb);
	}
}

/* demo_glz2: only the color of a face turned to the viewer */
static void demo_glz2(int32_t normal, unsigned short *color)
{
	if (normal >= 0)
		*color = (*color & 0xff00) | (*color >> 1 & 1);
}

static void (*demomode)(int32_t, unsigned short *);

/* polylist: sides, color, x, y, ... ; 0 ends */
static unsigned short polylist[256];

static void easypolylist(const int *polys)
{
	unsigned short *pl = polylist;
	int last = -1;

	while (*polys) {
		int n = *polys++, i;
		unsigned short *cnt = pl + 2;
		unsigned short *v;
		int32_t a, b;
		short *x;

		pl[1] = *polys++;
		v = cnt;
		for (i = 0; i < n; i++) {
			int idx = *polys++;

			if (idx == last)
				continue;
			last = idx;
			*v++ = proj[idx][0];
			*v++ = proj[idx][1];
		}
		if (v[-2] == cnt[0] && v[-1] == cnt[1])
			v -= 2;
		pl[0] = (v - cnt) / 2;
		x = (short *)cnt;
		a = (int32_t)(short)(x[0] - x[2]) * (short)(x[1] - x[5]);
		b = (int32_t)(short)(x[1] - x[3]) * (short)(x[0] - x[4]);
		demomode(a - b, &pl[1]);
		pl = v;
	}
	*pl = 0;
}

/* NEW.ASM */

#define MAXLINES 512
static struct ne {
	int32_t x, dx;
	short y1, y2;
	unsigned short color;
	int next;		/* index + 1, 0 ends */
} ne[MAXLINES];
static int nec, nep[256];

/* the lists of color changes: offset on the screen, color to xor */
static unsigned short newdata[2][16384][2];
static int ndp0, ndp;

static void ng_init(void)
{
	nec = 0;
	ndp0 ^= 1;
	ndp = 0;
	memset(nep, 0, sizeof nep);
	if (!newdata[0][0][0])
		newdata[0][0][0] = 0xffff;
	if (!newdata[1][0][0])
		newdata[1][0][0] = 0xffff;
}

static void ng_add(const unsigned short *pl)
{
	while (*pl) {
		int n = pl[0], i;
		unsigned short color = pl[1];
		const short *v = (const short *)pl + 2;

		for (i = 0; i < n && nec < MAXLINES; i++) {
			const short *s = v + i * 2;
			const short *d = v + (i + 1 < n ? i + 1 : 0) * 2;
			struct ne *e = &ne[nec];
			short y1 = s[1], y2 = d[1], x1 = s[0], x2 = d[0];
			int k;

			if (y1 > y2) {
				short t = y1;

				y1 = y2;
				y2 = t;
				x1 = d[0];
				x2 = s[0];
			}
			if (y1 == y2)
				continue;
			e->color = color;
			e->y1 = y1;
			e->y2 = y2;
			e->x = (int32_t)((uint32_t)(unsigned short)x1 << 16);
			e->dx = (int32_t)((uint32_t)(unsigned short)(x2 - x1)
					<< 16) / (unsigned short)(y2 - y1);
			if (y1 < 0) {
				if (y2 <= 0)
					continue;
				e->x += (int32_t)((uint32_t)e->dx *
						  (unsigned short)-y1);
				e->y1 = y1 = 0;
			}
			if (y1 > 255)
				continue;
			/* the same edge again (two faces): xor its color */
			for (k = nep[y1]; k; k = ne[k - 1].next) {
				struct ne *o = &ne[k - 1];

				if (o->y2 == e->y2 && o->x == e->x &&
				    o->dx == e->dx) {
					o->color ^= color & 0xff;
					break;
				}
			}
			if (k)
				continue;
			e->next = nep[y1];
			nep[y1] = ++nec;
		}
		pl += 2 + n * 2;
	}
}

static void ng_pass2(void)
{
	static int nl[MAXLINES];
	int nn = 0, y, k, j;
	unsigned short (*out)[2] = newdata[ndp0];

	ndp = 0;
	for (y = 0; y < 200; y++) {
		int kept = 0;
		unsigned short cx = 0x8000;

		for (k = nep[y]; k; k = ne[k - 1].next)
			nl[nn++] = k - 1;
		/* insertion sort by x */
		for (k = 1; k < nn; k++) {
			int e = nl[k];

			for (j = k - 1; j >= 0 && ne[e].x < ne[nl[j]].x; j--)
				nl[j + 1] = nl[j];
			nl[j + 1] = e;
		}
		for (k = 0; k < nn; k++) {
			struct ne *e = &ne[nl[k]];
			short x;

			if (y >= e->y2)
				continue;
			nl[kept++] = nl[k];
			x = (short)((uint32_t)e->x >> 16);
			e->x += e->dx;
			if (x > 319)
				x = 319;
			if (x < 1)
				x = 1;
			if ((unsigned short)x == cx) {
				/* (compares with the last color, as the code
				   did, so never) */
				out[ndp - 1][1] ^= e->color;
				continue;
			}
			out[ndp][0] = x + y * 320;
			out[ndp][1] = e->color;
			ndp++;
			cx = e->color;
		}
		nn = kept;
	}
	out[ndp][0] = 63999;
	out[ndp][1] = 0;
	out[ndp + 1][0] = 0xffff;
	out[ndp + 1][1] = 0;
	ndp += 2;
}

static void fill(unsigned *di, unsigned to, unsigned char al)
{
	for (; *di < to; (*di)++)
		vga_write(*di, al | bgpic[*di]);
}

/* draw where the colors differ from the last frame's */
static void ng_pass3(void)
{
	const unsigned short (*nw)[2] = (const void *)newdata[ndp0];
	const unsigned short (*ls)[2] = (const void *)newdata[ndp0 ^ 1];
	unsigned di = 0;
	unsigned char al = 0, ah = 0;

	for (;;) {
		unsigned short dx = ls[0][0], cx = nw[0][0];

		if (dx == cx && cx == 0xffff)
			return;
		if (dx <= cx) {
			if (al != ah)
				fill(&di, dx, al);
			di = dx;
			ah ^= ls[0][1];
			ls++;
		} else {
			if (al != ah)
				fill(&di, cx, al);
			di = cx;
			al ^= nw[0][1];
			nw++;
		}
	}
}

/* MAIN.C */

#define ZZZ 50
#define QQQ 99

static const int32_t points[] = { 14,
	-100*ZZZ, -100*ZZZ, -100*ZZZ,
	100*ZZZ, -100*ZZZ, -100*ZZZ,
	100*ZZZ, 100*ZZZ, -100*ZZZ,
	-100*ZZZ, 100*ZZZ, -100*ZZZ,
	-100*ZZZ, -100*ZZZ, 100*ZZZ,
	100*ZZZ, -100*ZZZ, 100*ZZZ,
	100*ZZZ, 100*ZZZ, 100*ZZZ,
	-100*ZZZ, 100*ZZZ, 100*ZZZ,
	0*ZZZ, 0*ZZZ, -170*ZZZ,
	0*ZZZ, 0*ZZZ, 170*ZZZ,
	170*ZZZ, 0*ZZZ, 0*ZZZ,
	-170*ZZZ, 0*ZZZ, 0*ZZZ,
	0*ZZZ, 170*ZZZ, 0*ZZZ,
	0*ZZZ, -170*ZZZ, 0*ZZZ };
static const int32_t pointsb[] = { 14,
	-60*QQQ, -60*QQQ, -60*QQQ,
	60*QQQ, -60*QQQ, -60*QQQ,
	60*QQQ, 60*QQQ, -60*QQQ,
	-60*QQQ, 60*QQQ, -60*QQQ,
	-60*QQQ, -60*QQQ, 60*QQQ,
	60*QQQ, -60*QQQ, 60*QQQ,
	60*QQQ, 60*QQQ, 60*QQQ,
	-60*QQQ, 60*QQQ, 60*QQQ,
	0, 0, -105*QQQ,
	0, 0, 105*QQQ,
	105*QQQ, 0, 0,
	-105*QQQ, 0, 0,
	0, 105*QQQ, 0,
	0, -105*QQQ, 0 };
static int32_t points2[256], points2b[256];

static const int epolys[] = {
	3,0x4002,0,1,8, 3,0x4004,1,2,8, 3,0x4006,2,3,8, 3,0x4008,3,0,8,
	3,0x400a,2,1,10, 3,0x400c,1,5,10, 3,0x400e,5,6,10, 3,0x4010,6,2,10,
	3,0x4012,2,6,12, 3,0x4014,6,7,12, 3,0x4016,7,3,12, 3,0x4018,3,2,12,
	3,0x401a,0,3,11, 3,0x401c,3,7,11, 3,0x401e,7,4,11, 3,0x4020,4,0,11,
	3,0x4022,5,1,13, 3,0x4024,1,0,13, 3,0x4026,0,4,13, 3,0x4028,4,5,13,
	3,0x402a,5,4,9, 3,0x402c,4,7,9, 3,0x402e,7,6,9, 3,0x4030,6,5,9,
	0 };
static const int epolysb[] = {
	3,0x4004,0,1,8, 3,0x4002,1,2,8, 3,0x4004,2,3,8, 3,0x4002,3,0,8,
	3,0x4004,2,1,10, 3,0x4002,1,5,10, 3,0x4004,5,6,10, 3,0x4002,6,2,10,
	3,0x4004,2,6,12, 3,0x4002,6,7,12, 3,0x4004,7,3,12, 3,0x4002,3,2,12,
	3,0x4004,0,3,11, 3,0x4002,3,7,11, 3,0x4004,7,4,11, 3,0x4002,4,0,11,
	3,0x4004,5,1,13, 3,0x4002,1,0,13, 3,0x4004,0,4,13, 3,0x4002,4,5,13,
	3,0x4004,5,4,9, 3,0x4002,4,7,9, 3,0x4004,7,6,9, 3,0x4002,6,5,9,
	0 };

static void copper(void)
{
	int a;

	repeat++;
	vga_outp(0x3c8, 0);
	for (a = 0; a < 16 * 3; a++)
		vga_outp(0x3c9, pal[a]);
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
		fprintf(stderr, "glenz: can't read %s\n", name);
		return -1;
	}
	return 0;
}

static void putrow(int ry, const unsigned char *src)
{
	int x;

	for (x = 0; x < 320; x++)
		vga_write(ry * 320 + x, src ? src[x] : 0);
}

int glenz_vga(void)
{
	int a, b = 0, c, y, rx, ry, rz, r, g, zpos = 7500, y1 = 0, y2 = 0;
	int ypos, yposa, ya, yy, boingm = 6, boingd = 7;
	int jello = 0, jelloa = 0;
	int xscale = 120, yscale = 120, zscale = 120, bscale = 0;
	int oxp = 0, oyp = 0, ozp = 0, oxb = 0, oyb = 0, ozb = 0;
	const unsigned char *fcpic = fc + 768 + 16;
	int matrix[9];

	if (load("fc.bin", fc, sizeof fc) < 0)
		return 1;

	/* testasm leaves mode 13h */
	vga_outpw(0x3c4, 0x0f02);
	for (a = 0; a < 65535; a++)
		vga_write(a, 0);
	vga_setmode(0x13);

	vga_outp(0x3c8, 0);
	for (a = 0; a < 768; a++)
		vga_outp(0x3c9, 0);
	vga_outp(0x3c8, 0);
	for (a = 0; a < 16 * 3; a++)
		vga_outp(0x3c9, fc[a + 16]);
	yy = 0;
	ya = 0;
	while (!dis_exit()) {
		ya++;
		yy += ya;
		if (yy > 48 * 16) {
			yy -= ya;
			ya = -ya * 2 / 3;
			if (ya > -4 && ya < 4)
				break;
		}
		y = yy / 16;
		y1 = 130 + y / 2;
		y2 = 130 + y * 3 / 2;
		if (y2 != y1)
			b = 25600 / (y2 - y1);
		for (ry = y1 - 4; ry < y1; ry++)
			if (ry <= 199)
				putrow(ry, NULL);
		for (c = 0, ry = y1; ry < y2; ry++, c += b)
			if (ry <= 199)
				putrow(ry, fcpic + c / 256 * 320);
		for (c = 0; c < 16; c++, ry++)
			if (ry <= 199)
				putrow(ry, c > 7 ? NULL : fcpic + (100 + c) * 320);
		vga_frame();
	}

	while (!dis_exit() && dis_getmframe() < 300)
		vga_poll();
	vga_frame();

	memcpy(backpal, fc + 16, 16 * 3);
	for (a = 0; a < 256; a++) {
		b = a < 16 ? a : a & 7;
		r = backpal[b * 3 + 0];
		g = backpal[b * 3 + 1];
		b = backpal[b * 3 + 2];
		if ((a & 8) && a > 15) {
			r += 16;
			g += 16;
			b += 16;
		}
		tmppal[a * 3 + 0] = r > 63 ? 63 : r;
		tmppal[a * 3 + 1] = g > 63 ? 63 : g;
		tmppal[a * 3 + 2] = b > 63 ? 63 : b;
	}
	vga_outp(0x3c8, 0);
	for (a = 0; a < 768; a++)
		vga_outp(0x3c9, tmppal[a]);
	lightshift = 9;
	rx = ry = rz = 0;
	ypos = -9000;
	yposa = 0;
	vga_frame();
	for (a = 0; a < 64000; a++)
		bgpic[a] = vga_read(a);

	while (!dis_exit() && dis_getmframe() < 333)
		vga_poll();

	memcpy(pal, backpal, 16 * 3);
	dis_partstart();
	vga_frame();

	vga_outp(0x3c7, 0);
	for (a = 0; a < 16 * 3; a++)
		pal[a] = vga_inp(0x3c9);
	vga_setcopper(0, copper);
	while (frame < 7000 && !dis_exit()) {
		a = dis_musplus();
		if (a < 0 && a > -16)
			break;

		repeat = vga_frame();
		vga_outp(0x3c8, 0);
		for (a = 0; a < 16 * 3; a++)
			vga_outp(0x3c9, pal[a]);

		while (repeat--) {
			frame++;
			rx += 32;
			ry += 7;
			rx %= 3 * 3600;
			ry %= 3 * 3600;
			rz %= 3 * 3600;

			if (frame > 900) {
				a = frame - 900;
				b = frame - 900;
				if (b > 50)
					b = 50;
				oxp = sin1024[(a * 3) & 1023] * b / 10;
				oyp = sin1024[(a * 5) & 1023] * b / 10;
				ozp = (sin1024[(a * 4) & 1023] / 2 + 128) * b / 16;
				if (frame > 1800) {
					a = frame - 1800 + 64;
					if (a > 1024)
						a = 1024;
					oxb = (long)-sin1024[(a * 6) & 1023] * a / 40;
					oyb = (long)-sin1024[(a * 7) & 1023] * a / 40;
					ozb = (long)(sin1024[(a * 8) & 1023] + 128) *
									a / 40;
				} else {
					oxb = -sin1024[(a * 6) & 1023];
					oyb = -sin1024[(a * 7) & 1023];
					ozb = sin1024[(a * 8) & 1023] + 128;
				}
				b = 1800 - frame;
				if (b < 0) {
					if (b < -99)
						b = -99;
					oyp -= b * b / 2;
				}
			}

			if (frame > 800) {
				if (frame > 1220 + 789) {
					if (xscale > 0) xscale -= 1;
					if (yscale > 0) yscale -= 1;
					if (zscale > 0) zscale -= 1;
					if (bscale > 0) bscale -= 1;
				} else if (frame > 1400 + 789) {
					if (bscale > 0) bscale -= 8;
					if (bscale < 0) bscale = 0;
				} else {
					if (bscale < 180)
						bscale += 2;
					else
						bscale = 180;
				}
				if (bscale > xscale)
					lightshift = 10;
			} else {
				if (frame < 640 + 70) {
					yposa += 31;
					ypos += yposa / 40;
					if (ypos > -300) {
						ypos -= yposa / 40;
						yposa = -yposa * boingm / boingd;
						boingm += 2;
						boingd++;
					}
					if (ypos > -900 && yposa > 0) {
						jello = (ypos + 900) * 5 / 3;
						jelloa = 0;
					}
				} else {
					if (ypos > -2800)
						ypos -= 16;
					else if (ypos < -2800)
						ypos += 16;
				}
				yscale = xscale = 120 + jello / 30;
				zscale = 120 - jello / 30;
				a = jello;
				jello += jelloa;
				if ((a < 0 && jello > 0) || (a > 0 && jello < 0))
					jelloa = jelloa * 5 / 6;
				a = jello / 20;
				jelloa -= a;
			}

			if (frame > 1280 + 789) {
				b = 1280 + 789 + 64 - frame;
				if (b < 0)
					b = 0;
				for (a = 0; a < 16 * 3; a++)
					pal[a] = backpal[a] * b / 64;
			} else if (frame > 700) {
				if (frame < 765) {
					b = 764 - frame;
					if (b < 0)
						b = 0;
					for (a = 0; a < 16 * 3; a++)
						pal[a] = backpal[a] * b / 64;
				} else if (frame < 790) {
					y = 150 + (frame - 765) * 2;
					memset(bgpic + y * 320, 0, 640);
					for (a = 0; a < 640; a++)
						vga_write(y * 320 + a, 0);
					if (frame > 785)
						for (a = 0; a < 16; a++) {
							r = g = b = 0;
							if (a & 1) r += 10;
							if (a & 2) r += 30;
							if (a & 4) r += 20;
							if (a & 8) {
								r += 16;
								g += 16;
								b += 16;
							}
							backpal[a * 3 + 0] = r > 63 ? 63 : r;
							backpal[a * 3 + 1] = g > 63 ? 63 : g;
							backpal[a * 3 + 2] = b > 63 ? 63 : b;
						}
				} else if (frame < 795)
					memcpy(pal, backpal, 16 * 3);
			}
		}

		ng_init();

		if (xscale > 4) {
			demomode = demo_glz;
			cmatrix_yxz(rx, ry, rz, matrix);
			setmatrix(matrix, 0, 0, 0);
			rotlist(points2b, points);
			matrix[0] = xscale * 64;
			matrix[1] = 0;
			matrix[2] = 0;
			matrix[3] = 0;
			matrix[4] = yscale * 64;
			matrix[5] = 0;
			matrix[6] = 0;
			matrix[7] = 0;
			matrix[8] = zscale * 64;
			setmatrix(matrix, oxp, ypos + 1500 + oyp, zpos + ozp);
			rotlist(points2, points2b);
			if (frame < 800)
				cliplist(points2);
			projlist(points2);
			easypolylist(epolys);
			ng_add(polylist);
		}

		if (frame > 800 && bscale > 4) {
			demomode = demo_glz2;
			cmatrix_yxz(3600 - rx / 3, 3600 - ry / 3, 3600 - rz / 3,
								matrix);
			setmatrix(matrix, 0, 0, 0);
			rotlist(points2b, pointsb);
			matrix[0] = bscale * 64;
			matrix[1] = 0;
			matrix[2] = 0;
			matrix[3] = 0;
			matrix[4] = bscale * 64;
			matrix[5] = 0;
			matrix[6] = 0;
			matrix[7] = 0;
			matrix[8] = bscale * 64;
			setmatrix(matrix, oxb, ypos + 1500 + oyb, zpos + ozb);
			rotlist(points2, points2b);
			projlist(points2);
			easypolylist(epolysb);
			ng_add(polylist);
		}

		ng_pass2();
		ng_pass3();
	}
	vga_setcopper(0, NULL);
	return 0;
}
