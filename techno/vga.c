/*
 * -v: TECHNO (KOE) on the VGA, as KOE.C, KOEA.ASM, KOEB.ASM and
 * POLYCLIP.ASM drew it in mode 0Dh (320x200, 16 colors, planar):
 *
 * the interference: the ring picture (CIRCLE, 3 planes) mirrored into
 * a 640x400 screen in planes 0-2, shown 320x200 at a time through the
 * CRTC start and the pel panning; then (KOEA) the other rings (CIRCLE2)
 * copied a line at a time into plane 3 from eight copies shifted a pixel
 * each, waving; the palettes rotating;
 * the flashes and the four columns falling away;
 * the bands: each frame's bars outlined into a 1 bit buffer (edges XORed,
 * clipped to the screen) and filled across, into one plane of one of
 * eight pages, the plane changing every eight frames, so each page shows
 * the frame with the last three (4, 8 and 12 frames back for doit3) and
 * the colors count them;
 * then the troll (troll.c).
 */

#include <stdlib.h>
#include <string.h>
#include "../dis/dis.h"
#include "graphics.h"
#include "vga.h"
#include "sin1024.h"
#include "koe.h"

extern char pal[16 * 16 * 3];			/* koe.c: the bands' */
extern unsigned char power0[];			/* koea.c */
extern const unsigned char circle[24000], circle2[8000];

static unsigned char flip8[256];
static unsigned char *circles[8];		/* 32 KB each */
static unsigned char vbuf[8000];		/* 320x200, 1 bit */
static unsigned vram;				/* offset in A000 */
static int pl = 1, plv;
static int curpal;

static int sar(int v, int n)
{
	return v >= 0 ? v >> n : ~(~v >> n);
}

/* ---- the interference ---- */

/* mode 13 (0Dh), the attribute palette straight, the overscan 255, the
   DAC black */
static void resetmode13(void)
{
	int i;

	vga_setmode(0x0d);
	vga_inp(0x3da);
	for (i = 0; i < 16; i++) {
		vga_outp(0x3c0, i);
		vga_outp(0x3c0, i);
	}
	vga_outp(0x3c0, 0x11);
	vga_outp(0x3c0, 255);
	vga_outp(0x3c0, 32);
	vga_outp(0x3c8, 0);
	for (i = 0; i < 768; i++)
		vga_outp(0x3c9, 0);
}

static void outpal(int start, const unsigned char *p, int n)
{
	vga_outp(0x3c8, start);
	while (n--)
		vga_outp(0x3c9, *p++);
}

static void pelpan(int v)
{
	vga_inp(0x3da);
	vga_outp(0x3c0, 0x13);
	vga_outp(0x3c0, v);
	vga_outp(0x3c0, 0x20);
}

static void setstart(unsigned s)
{
	vga_outpw(0x3d4, 0x0c | (s & 0xff00));
	vga_outpw(0x3d4, 0x0d | (s & 0xff) << 8);
}

/* a line of the picture (planes of 40 bytes from src) into the planes from
   plane p on at d, and mirrored at d + 40 (bltline, bltlinerev) */
static void bltlines(const unsigned char *src, unsigned d, int p, int n)
{
	int i, k;

	for (k = 0; k < n; k++, src += 40) {
		for (i = 0; i < 40; i++) {
			vga_mem[p + k][d + i] = src[i];
			vga_mem[p + k][d + 40 + i] = flip8[src[39 - i]];
		}
	}
}

/* rotate1: the whole buffer a pixel to the right, the carry running from
   each byte into the next (bytes 32 to 31935, as the loop goes) */
static void rotate1(const unsigned char *s, unsigned char *d)
{
	int i, c = 0, n;

	for (i = 32; i < 32 + 997 * 32; i++) {
		n = s[i] & 1;
		d[i] = (unsigned char)(s[i] >> 1 | c << 7);
		c = n;
	}
}

static void init_interference(void)
{
	int r, i;

	vga_outpw(0x3d4, 0x2813);
	for (i = 0; i < 256; i++) {
		int b, f = 0;
		for (b = 0; b < 8; b++)
			if (i & 1 << b)
				f |= 0x80 >> b;
		flip8[i] = (unsigned char)f;
	}
	for (i = 0; i < 8; i++)
		if (!circles[i])
			circles[i] = calloc(32768, 1);

	/* CIRCLE2 into plane 2, then from there the eight copies */
	for (r = 0; r < 200; r++) {
		bltlines(circle2 + r * 40, r * 80, 2, 1);
		bltlines(circle2 + r * 40, 80 * (399 - r), 2, 1);
	}
	memcpy(circles[0], vga_mem[2], 32000);
	for (i = 0; i < 7; i++)
		rotate1(circles[i], circles[i + 1]);

	/* CIRCLE into planes 0-2 */
	for (r = 0; r < 200; r++) {
		bltlines(circle + r * 120, r * 80, 0, 3);
		bltlines(circle + r * 120, 80 * (399 - r), 0, 3);
	}
}

/* KOEB: the rings still in the middle (sizefade stays 0), a cyan band
   rotating through the palette, fading in and on to white; plane 3 isn't
   drawn (jmp @@OVER3) */
static void interference_koeb(void)
{
	static const unsigned char pal0[16 * 3] = {
		0,30,40, 0,0,0, 0,0,0, 0,0,0, 0,0,0, 0,0,0, 0,0,0, 0,0,0,
		0,30,40, 0,0,0, 0,0,0, 0,0,0, 0,0,0, 0,0,0, 0,0,0, 0,0,0
	};
	unsigned char p[16 * 3];
	int framecount = 0, palanimc = 0, palfader = 0, scrnposl = 0;
	int i, k;

	memset(p, 0, sizeof p);
	for (;;) {
		pelpan(scrnposl);
		outpal(0, p, 16 * 3);
		vga_frame();

		palanimc -= 3;
		if (palanimc < 0)
			palanimc = 8 * 3 - 3;
		palfader += 2;
		if (palfader > 512)
			palfader = 512;
		for (k = 0; k < 2; k++) {
			for (i = 0; i < 8 * 3; i++) {
				int c = pal0[palanimc + i];
				if (palfader <= 256)
					c = c * palfader >> 8;
				else if ((c += palfader - 256) > 63)
					c = 63;
				p[k * 8 * 3 + i] = (unsigned char)c;
			}
		}

		/* scrnx 160, scrny 100 */
		scrnposl = 160 & 7;
		setstart(80 * 100 + (160 >> 3));

		if (++framecount == 256 || dis_exit())
			break;
	}
}

/* KOEA: the rings moving with the CRT start while the other rings, waving
   more and more, move across them in plane 3; the palettes rotate */
static unsigned char kpal[16 * 3];

static void interference_koea(void)
{
	static const unsigned char pal1[16 * 3] = {
		30,30*8/9,30, 60,60*8/9,60, 50,50*8/9,50, 40,40*8/9,40,
		30,30*8/9,30, 20,20*8/9,20, 10,10*8/9,10,  0, 0*8/9, 0,
		30,30*8/9,30, 60,60*8/9,60, 50,50*8/9,50, 40,40*8/9,40,
		30,30*8/9,30, 20,20*8/9,20, 10,10*8/9,10,  0, 0*8/9, 0
	};
	static const unsigned char pal2[16 * 3] = {
		 0, 0*7/9, 0, 10,10*7/9,10, 20,20*7/9,20, 30,30*7/9,30,
		40,40*7/9,40, 50,50*7/9,50, 60,60*7/9,60, 30,30*7/9,30,
		 0, 0*7/9, 0, 10,10*7/9,10, 20,20*7/9,20, 30,30*7/9,30,
		40,40*7/9,40, 50,50*7/9,50, 60,60*7/9,60, 30,30*7/9,30
	};
	int framecount = 0, palanimc = 0, patdir = 0, scrnpos = 0;
	int scrnposl = 0, scrnrot = 0, sinurot = 0, overrot = 211, overx = 0;
	int overya = 0, sinuspower = 0, powercnt = 0, scrnx, scrny;
	int y, i, o, r;

	do {
		/* what the original wrote just after the retrace, for the
		   frame then shown, goes in before it here: vga_frame shows
		   the VGA as it is at the retrace. Plane 3 was copied faster
		   than the beam scanned it, so it's drawn for this frame's
		   start and panning too */
		pelpan(scrnposl);

		palanimc += patdir;
		if (palanimc < 0)
			palanimc = 8 * 3 - 3;
		if (palanimc >= 8 * 3)
			palanimc = 0;
		memcpy(kpal, pal1 + palanimc, 8 * 3);
		memcpy(kpal + 8 * 3, pal2 + palanimc, 8 * 3);
		outpal(0, kpal, 16 * 3);

		/* plane 3, a line at a time */
		{
			unsigned di = scrnpos, si = 0;
			int bp = sinurot = (sinurot + 7) & 1023;

			for (y = 0; y < 200; y++, di += 80, si += 80) {
				int bx, ax;
				const unsigned char *c;

				bp = (bp + 9) & 1023;
				bx = (sar(sin1024[bp], 3) & 0xff) | sinuspower << 8;
				ax = (signed char)power0[bx] - scrnposl + overx;
				c = circles[7 - (ax & 7)] +
					((si + sar(ax, 3) + overya) & 0xffff);
				for (i = 0; i < 44; i++)
					vga_mem[3][(di + i) & 0xffff] = c[i];
			}
		}
		vga_frame();

		/* MOVE */
		r = dis_musrow() & 7;
		if (r == 0 || r == 4)
			patdir = -3;

		scrnrot = (scrnrot + 5) & 1023;
		scrnx = sar(sin1024[scrnrot], 2) + 160;
		scrny = sar(sin1024[(scrnrot + 256) & 1023], 2) + 100;
		overrot = (overrot + 7) & 1023;
		overx = sar(sin1024[overrot], 2) + 160;
		overya = (unsigned short)((sar(sin1024[(overrot + 256) & 1023],
							2) + 100) * 80);
		scrnposl = scrnx & 7;
		scrnpos = (unsigned short)(80 * scrny + sar(scrnx, 3));
		setstart(scrnpos);

		if (framecount >= 70 * 5 && ++powercnt >= 16) {
			powercnt = 0;
			if (sinuspower < 15)
				sinuspower++;
		}
		framecount++;
		/* until music frame 925 (13 s without music) */
	} while (!dis_exit() && (dis_muspos(&o, &r) ?
			dis_getmframe() < 925 : framecount < 70 * 13));
}

/* ---- the flashes ---- */

static int flashpal[16 * 3];

static void flash(int i)
{
	int a;

	if (i == -1) {
		vga_outp(0x3c7, 0);
		for (a = 0; a < 16 * 3; a++)
			flashpal[a] = vga_inp(0x3c9);
	} else {
		vga_frame();
		vga_outp(0x3c8, 0);
		for (a = 0; a < 16 * 3; a++)
			vga_outp(0x3c9, (flashpal[a] * (256 - i) + 63 * i) >> 8);
	}
}

static void flashes(void)
{
	flash(-1);
	flash(32);
	flash(64);
	flash(192);
	flash(256);
}

static void waitrow7(void)
{
	while (!dis_exit() && (dis_musrow() & 7) != 7)
		vga_poll();
}

/* ---- the bands ---- */

static int waitborder(void)
{
	static int lasta = 0;
	int a, r;

	a = dis_musrow();
	if (a != lasta) {
		lasta = a;
		if ((a & 7) == 7)
			curpal = 15;
	}
	r = vga_frame();
	if (r > 10)
		r = 10;
	if (r < 0)
		r = 1;
	outpal(0, (unsigned char *)pal + 16 * 3 * curpal, 16 * 3);
	if (curpal)
		curpal--;
	return r;
}

/* POLYCLIP.ASM: the edge (x1,y1)-(x2,y2) clipped to the screen in y
   (clipliney) or x (cliplinex); nonzero if all out */
static int clipline(short *c, int isy)
{
	/* c: x1, y1, x2, y2 */
	int w1 = isy ? 1 : 0, v1 = isy ? 0 : 1;
	int mn = 0, mx = isy ? 199 : 319;
	int f1 = 0, f2 = 0;

	if (c[w1] < mn) f1 |= 1;
	if (c[w1] > mx) f1 |= 2;
	if (c[w1 + 2] < mn) f2 |= 1;
	if (c[w1 + 2] > mx) f2 |= 2;
	if (f1 & f2)
		return 1;
#define CLIP(va, vb, wa, wb, wl) do { \
		short d = (short)(c[wb] - c[wa]); \
		if (d) c[va] = (short)((short)(c[vb] - c[va]) * \
			(short)((wl) - c[wa]) / d + c[va]); \
		c[wa] = (short)(wl); } while (0)
	if (f1 & 1) CLIP(v1, v1 + 2, w1, w1 + 2, mn);
	if (f1 & 2) CLIP(v1, v1 + 2, w1, w1 + 2, mx);
	if (f2 & 1) CLIP(v1 + 2, v1, w1 + 2, w1, mn);
	if (f2 & 2) CLIP(v1 + 2, v1, w1 + 2, w1, mx);
#undef CLIP
	return 0;
}

/* one pass of clipanypoly: the polygon's edges clipped in y or x, the
   points kept that aren't the one before */
static int clippass(short (*in)[2], int n, short (*out)[2], int isy)
{
	int k, m = 0, i;
	short last[2] = { (short)0x8000, (short)0x8000 }, c[4];

	for (k = 0; k < n; k++) {
		i = k == 0 ? n - 1 : k - 1;
		c[0] = in[i][0]; c[1] = in[i][1];
		c[2] = in[k][0]; c[3] = in[k][1];
		if (clipline(c, isy))
			continue;
		if (c[0] != last[0] || c[1] != last[1]) {
			out[m][0] = last[0] = c[0];
			out[m][1] = last[1] = c[1];
			m++;
		}
		if (c[2] != last[0] || c[3] != last[1]) {
			out[m][0] = last[0] = c[2];
			out[m][1] = last[1] = c[3];
			m++;
		}
	}
	if (m && out[0][0] == last[0] && out[0][1] == last[1])
		m--;
	return m;
}

/* drawline: XOR a pixel on each row the edge crosses, the bottom row
   left out, into vbuf */
static void drawline(int x1, int y1, int x2, int y2)
{
	int h, xc, err, step, x, y;

	if (y1 == y2)
		return;
	if (y1 > y2) {
		int t = y1; y1 = y2; y2 = t;
		t = x1; x1 = x2; x2 = t;
	}
	h = y2 - y1;
	step = x1 < x2 ? 1 : -1;
	xc = x1 < x2 ? x2 - x1 : x1 - x2;
	err = -(h >> 1);
	for (x = x1, y = y1; ; y++) {
		vbuf[y * 40 + (x >> 3)] ^= (unsigned char)(0x80 >> (x & 7));
		if (y == y2 - 1)
			break;
		err += xc;
		while (err >= 0) {
			x += step;
			err -= h;
		}
	}
}

static void box(int x1, int y1, int x2, int y2, int x3, int y3, int x4,
		   int y4)
{
	short in[4][2], a[32][2], b[32][2];
	int n, i;

	in[0][0] = (short)x1; in[0][1] = (short)y1;
	in[1][0] = (short)x2; in[1][1] = (short)y2;
	in[2][0] = (short)x3; in[2][1] = (short)y3;
	in[3][0] = (short)x4; in[3][1] = (short)y4;
	n = clippass(in, 4, a, 1);
	if (n < 3) {
		/* a line or nothing: drawn as one edge, which XORs nothing
		   that stays (a line's two edges cancel) */
		return;
	}
	n = clippass(a, n, b, 0);
	for (i = 0; i < n; i++) {
		int j = i + 1 == n ? 0 : i + 1;
		drawline(b[i][0], b[i][1], b[j][0], b[j][1]);
	}
}

/* blit16 (stride 40) and blit16b (80): vbuf filled across each row, from
   black at the left, into the planes in the map mask */
static void blit(int stride)
{
	int y, i, b, par;

	for (y = 0; y < 200; y++) {
		par = 0;
		for (i = 0; i < 40; i++) {
			int s = vbuf[y * 40 + i], o = 0;
			for (b = 7; b >= 0; b--) {
				par ^= s >> b & 1;
				o |= par << b;
			}
			vga_write(vram + y * stride + i, o);
		}
	}
}

/* the bars: 11 of them across, h along, v across, around (wx, wy); the
   original's 16-bit ints */
static void bars(int rot, int vmul, int vdiv, int wx, int wy)
{
	short hx, hy, vx, vy, cx, cy;
	int c;

	hx = (short)(sin1024[rot & 1023] * 16 * 6 / 5);
	hy = (short)(sin1024[(rot + 256) & 1023] * 16);
	vx = (short)(sin1024[(rot + 256) & 1023] * 6 / 5);
	vy = (short)sin1024[(rot + 512) & 1023];
	vx = (short)((short)(vx * vmul) / vdiv);
	vy = (short)((short)(vy * vmul) / vdiv);
	for (c = -10; c < 11; c += 2) {
		cx = (short)(vx * c * 2);
		cy = (short)(vy * c * 2);
		box((short)(-hx - vx + cx) / 16 + wx,
		       (short)(-hy - vy + cy) / 16 + wy,
		       (short)(-hx + vx + cx) / 16 + wx,
		       (short)(-hy + vy + cy) / 16 + wy,
		       (short)(+hx + vx + cx) / 16 + wx,
		       (short)(+hy + vy + cy) / 16 + wy,
		       (short)(+hx - vx + cx) / 16 + wx,
		       (short)(+hy - vy + cy) / 16 + wy);
	}
}

/* show the frame drawn: page plv, then on to the next */
static void nextpage(int inc, unsigned base)
{
	vga_outpw(0x3d4, 0x0c | (plv * 0x20) << 8);
	plv = (plv + inc) & 7;
	vram = plv * 0x2000 + base;
	if (!plv) {
		pl <<= 1;
		if (pl > 15)
			pl = 1;
	}
}

static void doit1(int count)
{
	int rot = 45, vma = 0, vm = 50;

	waitborder();
	plv = 0; pl = 1;
	while (!dis_exit() && count > 0) {
		count -= waitborder();
		memset(vbuf, 0, sizeof vbuf);
		bars(rot, vm, 100, 160, 100);
		rot += 2;
		vm += vma;
		if (vm < 25) {
			vm -= vma;
			vma = -vma;
		}
		vma--;
		vga_outpw(0x3c4, 0x02 | pl << 8);
		blit(40);
		nextpage(1, 0);
	}
}

static void doit2(int count)
{
	int rot = 50, rota = 10, vma = 0, vm = 100 * 64;

	waitborder();
	plv = 0; pl = 1;
	while (!dis_exit() && count > 0) {
		count -= waitborder();
		memset(vbuf, 0, sizeof vbuf);
		bars(rot, vm / 64, 100, 160, 100);
		rot += rota / 10;
		vm += vma;
		if (vm < 0) {
			vm -= vma;
			vma = -vma;
		}
		vma--;
		rota++;
		vga_outpw(0x3c4, 0x02 | pl << 8);
		blit(40);
		nextpage(1, 0);
	}
}

/* the bars wander, then slide out to the right, on a screen twice as
   wide panned across */
static void doit3(int count)
{
	int rot = 45, rota = 10, rot2 = 0, vma = 0, vm = 100 * 64;
	int xpos = 320, xposa = 0, repeat = 1, a, wx, wy;

	waitborder();
	vga_outp(0x3c8, 0);
	for (a = 0; a < 16 * 3; a++)
		vga_outp(0x3c9, 0);
	vga_outpw(0x3c4, 0x0f02);
	memset(vga_mem, 0, sizeof vga_mem);
	vga_outpw(0x3d4, 0x0d | 40 << 8);
	vga_outpw(0x3d4, 0x0c);
	vga_outpw(0x3d4, 0x13 | 40 << 8);
	vram = 40;
	plv = 0; pl = 1;
	while (!dis_exit() && count > 0) {
		a = dis_getmframe();
		if (a > 2520) {
			if (xpos != 0)
				xpos = 0;
			else
				break;
		}
		if (count < 333) {
			while (repeat--) {
				xpos -= xposa / 4;
				if (xpos < 0)
					xpos = 0;
				else
					xposa++;
			}
			if (xpos == 0)
				break;
		}
		if (rot2 < 32) {
			wx = sin1024[rot2 & 1023] * rot2 / 8 + 160;
			wy = sin1024[(rot2 + 256) & 1023] * rot2 / 8 + 100;
		} else {
			wx = sin1024[rot2 & 1023] / 4 + 160;
			wy = sin1024[(rot2 + 256) & 1023] / 4 + 100;
		}
		rot2 += 17;
		/* the panning with the start, for the frame the retrace
		   shows (the original's went in just after it) */
		vga_outpw(0x3d4, 0x0d | (xpos / 8 & 0xff) << 8);
		pelpan(xpos & 7);
		count -= (repeat = waitborder());
		memset(vbuf, 0, sizeof vbuf);
		bars(rot, vm / 64, 100, wx, wy);
		rot += rota / 10;
		vm += vma;
		if (vm < 0) {
			vm -= vma;
			vma = -vma;
		}
		vma--;
		rota++;
		vga_outpw(0x3c4, 0x02 | pl << 8);
		blit(80);
		nextpage(2, 40);
	}
}

int koe_vga(void)
{
	int a, b, zy, zya, zly, y;

	while (!dis_exit() && dis_musplus() < -4)
		vga_poll();
	dis_setmframe(0);

	resetmode13();
	init_interference();
	interference_koeb();
	init_interference();

	if (!dis_exit()) {
		interference_koea();
		flashes();

		/* the 16 color screen the columns fall from, all color 15 */
		vga_outpw(0x3d4, 0x0013 | 20 << 8);
		vga_outpw(0x3d4, 0x000d);
		vga_outpw(0x3d4, 0x000c);
		pelpan(0);
		vga_outpw(0x3c4, 0x0f02);
		for (a = 0; a < 4; a++) {
			memset(vga_mem[a], 0, 64000);
			memset(vga_mem[a], 255, 8000);
		}
		for (a = 0; a < 16; a++) {
			flashpal[a * 3 + 0] = a * 6 / 2;
			flashpal[a * 3 + 1] = a * 7 / 2;
			flashpal[a * 3 + 2] = a * 8 / 2;
		}

		while (!dis_exit() && dis_musplus() < -3)
			vga_poll();
		waitrow7();

		for (b = 0; b < 4 && !dis_exit(); b++) {
			zy = 0; zya = 0;
			for (a = 256; a > -400; a -= 32) {
				zly = zy;
				zya++;
				zy += zya;
				for (y = zly; y < zy; y++) {
					int p;
					for (p = 0; p < 4; p++)
						memset(vga_mem[p] + y * 40 + b * 10,
									0, 10);
				}
				flash(a >= 0 ? a : 0);
			}
			waitrow7();
			flashes();
		}
	}

	vram = 0;
	doit1(70 * 6);
	doit2(70 * 12);
	doit3(70 * 14);
	troll();
	for (a = 0; a < 8; a++) {
		free(circles[a]);
		circles[a] = NULL;
	}
	return 0;
}
