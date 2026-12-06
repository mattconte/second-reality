/*
 * PLZCUBE as the original drew it, at 320x134 (main.c's -v): the end of
 * PLZPART.EXE (PLZPART/VECT.C with PLZFILL.C, PLZA.ASM, SPLINE.ASM and
 * COPPER.ASM) on the VGA of common/vga.c. The faces are drawn 4 pixels a
 * byte into three pages, every other frame 2 pixels on and panned back,
 * and each page's last drawing cleared around the new one.
 */

#include <stdio.h>
#include <string.h>
#include <math.h>
#include <stdint.h>
#include "dis.h"
#include "vga.h"
#include "plzcube.h"

#define SX sinit[kx]
#define SY sinit[ky]
#define SZ sinit[kz]
#define CX sinit[256 + kx]
#define CY sinit[256 + ky]
#define CZ sinit[256 + kz]

/* COPPER.ASM */
static volatile int frame_count;
static const unsigned char *cop_pal;
static int do_pal;
static int cop_start, cop_scrl;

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

/* PLZFILL.C */
static int sini[2000];
static unsigned vmem;			/* the page drawn: 160 bytes a line */
static unsigned char kuva[3][256][256];
static unsigned char dist1[256 + 64][256];	/* (read 64 rows on) */
static unsigned char pal[768];
static int clrtau[8][256][2];
static int clrptr;

static void initvect(void)
{
	int a, x, y;

	for (a = 0; a < 1524; a++)
		sini[a] = sin(a / 1024.0 * M_PI * 4) * 127;

	for (a = 1; a < 32; a++) {		/* must-sini-valk */
		pal[0 * 192 + a * 3] = 0;
		pal[0 * 192 + a * 3 + 1] = 0;
		pal[0 * 192 + a * 3 + 2] = a * 2;
	}
	for (a = 0; a < 32; a++) {
		pal[0 * 192 + a * 3 + 32 * 3] = a * 2;
		pal[0 * 192 + a * 3 + 1 + 32 * 3] = a * 2;
		pal[0 * 192 + a * 3 + 2 + 32 * 3] = 63;
	}
	for (a = 0; a < 32; a++) {		/* must-pun-kelt */
		pal[1 * 192 + a * 3] = a * 2;
		pal[1 * 192 + a * 3 + 1] = 0;
		pal[1 * 192 + a * 3 + 2] = 0;
	}
	for (a = 0; a < 32; a++) {
		pal[1 * 192 + a * 3 + 32 * 3] = 63;
		pal[1 * 192 + a * 3 + 1 + 32 * 3] = a * 2;
		pal[1 * 192 + a * 3 + 2 + 32 * 3] = 0;
	}
	for (a = 0; a < 32; a++) {		/* must-orans-viol */
		pal[2 * 192 + a * 3] = a;
		pal[2 * 192 + a * 3 + 1] = 0;
		pal[2 * 192 + a * 3 + 2] = a * 2 / 3;
	}
	for (a = 0; a < 32; a++) {
		pal[2 * 192 + a * 3 + 32 * 3] = 31 - a;
		pal[2 * 192 + a * 3 + 1 + 32 * 3] = a * 2;
		pal[2 * 192 + a * 3 + 2 + 32 * 3] = 21;
	}

	for (y = 0; y < 64; y++)
		for (x = 0; x < 256; x++) {
			int s = sini[(y * 4 + sini[x * 2]) & 511] / 4 + 32;

			kuva[0][y][x] = s;
			kuva[1][y][x] = s + 64;
			kuva[2][y][x] = s + 128;
		}
	for (y = 0; y < 128; y++)
		for (x = 0; x < 256; x++)
			dist1[y][x] = sini[y * 8] / 3;

	for (a = 0; a < 8 * 256; a++) {
		clrtau[0][a][0] = 640;
		clrtau[0][a][1] = 0;
	}
}

/* PLZA.ASM's variables; 16.16 */
static int yy;
static int32_t xx1, xx2, ax1, ax2;
static int32_t txx1, txy1, txx2, txy2, tax1, tay1, tax2, tay2;
static unsigned to;
static const unsigned char *from;	/* kuva */
static const unsigned char *dseg;	/* dist1, dd rows on */
static int ctau;			/* index of clrtau[clrptr][yy] */

static const unsigned char start_mask[4] = { 15, 14, 12, 8 };
static const unsigned char end_mask[4] = { 1, 3, 7, 15 };

#define HI(v)	((unsigned)(v) >> 16 & 0xffff)

/* the texel at bx = ty << 8 | tx, moved by the distortion there */
static int texel(unsigned bx)
{
	return from[(bx + dseg[bx & 0xffff]) & 0xffff];
}

/* the end of a line: on to the next, edges and texture */
static void nextline(void)
{
	to += 160;
	yy++;
	ctau++;
	xx1 += ax1;
	xx2 += ax2;
	txy1 += tay1;
	txx1 += tax1;
	txy2 += tay2;
	txx2 += tax2;
}

/* PLZA.ASM do_block: ycount lines of the face, from yy on. The texture
   is walked as the original's registers did, carries and all. */
static void do_block(int ycount)
{
	int *ct;

	for (; ycount > 0; ycount--) {
		unsigned di = to, x2, x1, n;

		if (yy >= 134)
			return;			/* y-clip */
		if (yy < 0) {
			nextline();
			continue;
		}
		ct = &clrtau[0][0][0] + ctau * 2;
		x2 = HI(xx2);
		if (x2 <= (unsigned)ct[0])
			ct[0] = x2;
		di += x2 >> 2;
		x1 = HI(xx1);
		if (x1 >= (unsigned)ct[1])
			ct[1] = x1;
		n = (x1 >> 2) - (x2 >> 2);
		if ((int)n < 0) {
			nextline();
			continue;
		}
		if (n == 0) {			/* singlebyte */
			unsigned bx = (txy2 >> 8 & 0xff00) | (txx2 >> 16 & 0xff);

			vga_outpw(0x3c4, 0x02 | (start_mask[x2 & 3] &
						end_mask[x1 & 3]) << 8);
			vga_write(di & 0xffff, texel(bx));
		} else if (n == 1) {		/* twobyte */
			unsigned bx2 = (txy2 >> 8 & 0xff00) | (txx2 >> 16 & 0xff);
			unsigned bx1 = (txy1 >> 8 & 0xff00) | (txx1 >> 16 & 0xff);
			int cl = texel(bx2), ch = texel(bx1);

			vga_outpw(0x3c4, 0x02 | start_mask[x2 & 3] << 8);
			vga_write(di & 0xffff, cl);
			vga_outpw(0x3c4, 0x02 | end_mask[x1 & 3] << 8);
			vga_write((di + 1) & 0xffff, ch);
		} else {
			uint32_t eax, ebx, ecx, edx, c;
			int32_t si = n - 1, addy, addx;
			unsigned p, odd = (n - 1) & 1;

			vga_outpw(0x3c4, 0x0f02);
			addy = (txy2 - txy1) / si;
			addx = (txx2 - txx1) / si;
			ebx = (uint32_t)txy1 << 16;	/* the y fraction */
			ecx = addy;
			edx = (uint32_t)addy << 16 | (uint32_t)addy >> 16;
			edx = (edx & 0xffff00ff) | (edx & 0xff) << 8;
			eax = (uint32_t)addx << 16 | (uint32_t)addx >> 16;
			edx = (edx & 0xffffff00) | (eax & 0xff);
			if (edx & 0x80)
				edx = (edx & 0xffff00ff) |
					((edx - 0x100) & 0xff00);
			ebx |= (txy1 >> 8 & 0xff00) | (txx1 >> 16 & 0xff);
			/* n - 1 texels, from di + n - 1 down to di + 1 */
			for (p = n - 1; p > 0; p--) {
				unsigned bx = ebx & 0xffff, k = n - 1 - p;
				int s = dseg[bx];
				int t = from[(bx + s) & 0xffff];

				c = ecx + eax < ecx;
				ecx += eax;
				/* an odd count's first went to al, then each pair's
				   first to ah and second to al */
				if (odd ? k == 0 || !(k & 1) : (k & 1))
					eax = (eax & 0xffffff00) | t;
				else
					eax = (eax & 0xffff00ff) | t << 8;
				{
					uint64_t sum = (uint64_t)ebx + edx + c;

					ebx = (uint32_t)sum;
					if (sum >> 32)
						ebx = (ebx & 0xffff00ff) |
							((ebx + 0x100) & 0xff00);
				}
				vga_write((di + p) & 0xffff, t);
			}
		}
		nextline();
	}
}

static int32_t fix(int v)
{
	return ((int32_t)v << 16) + 0x8000;
}

static void do_poly(int x1, int y1, int x2, int y2, int x3, int y3,
					int x4, int y4, int color, int dd)
{
	static const struct { int x, y; } txt[4] = {
		{ 64, 4 }, { 190, 4 }, { 190, 60 }, { 64, 60 }
	};
	struct { int x, y; } pnts[4];
	int a, n, m, s1, s2, d1, d2, dy1, dy2;

	dd = (dd + 1) & 63;
	pnts[0].x = x1; pnts[0].y = y1;
	pnts[1].x = x2; pnts[1].y = y2;
	pnts[2].x = x3; pnts[2].y = y3;
	pnts[3].x = x4; pnts[3].y = y4;

	for (n = 0, a = 1; a < 4; a++)
		if (pnts[a].y < pnts[n].y)
			n = a;

#define EDGE1() do { \
	dy1 = pnts[d1].y - pnts[s1].y; if (dy1 == 0) dy1++; \
	ax1 = 65536 * (pnts[d1].x - pnts[s1].x) / dy1; \
	xx1 = fix(pnts[s1].x); \
	txx1 = fix(txt[s1].x); txy1 = fix(txt[s1].y); \
	tax1 = 65536 * (txt[d1].x - txt[s1].x) / dy1; \
	tay1 = 65536 * (txt[d1].y - txt[s1].y) / dy1; } while (0)
#define EDGE2() do { \
	dy2 = pnts[d2].y - pnts[s2].y; if (dy2 == 0) dy2++; \
	ax2 = 65536 * (pnts[d2].x - pnts[s2].x) / dy2; \
	xx2 = fix(pnts[s2].x); \
	txx2 = fix(txt[s2].x); txy2 = fix(txt[s2].y); \
	tax2 = 65536 * (txt[d2].x - txt[s2].x) / dy2; \
	tay2 = 65536 * (txt[d2].y - txt[s2].y) / dy2; } while (0)

	s1 = n; s2 = n; d1 = (s1 + 1) & 3; d2 = (s2 - 1) & 3;
	EDGE1();
	EDGE2();

	yy = pnts[s1].y;
	from = &kuva[color][0][0];
	to = vmem + yy * 160;
	dseg = &dist1[dd][0];
	ctau = clrptr * 256 + yy;
	for (n = 0; n < 4;) {
		m = pnts[d1].y < pnts[d2].y ? pnts[d1].y : pnts[d2].y;
		do_block(m - yy);
		yy = m;
		if (pnts[d1].y == pnts[d2].y) {
			s1 = d1; d1 = (s1 + 1) & 3;
			s2 = d2; d2 = (s2 - 1) & 3; n += 2;
			EDGE1();
			EDGE2();
		} else if (pnts[d1].y < pnts[d2].y) {
			s1 = d1; d1 = (s1 + 1) & 3; n++;
			EDGE1();
		} else {
			s2 = d2; d2 = (s2 - 1) & 3; n++;
			EDGE2();
		}
	}
}

/* PLZA.ASM do_clear: what the page had 3 frames ago outside the new
   drawing, and the pixels next to the new edges */
static void do_clear(unsigned vm, int *otau, int *ntau)
{
	unsigned dx = vm, di, cx;
	int y;

	vga_outpw(0x3c4, 0x0f02);
	for (y = 0; y <= 134; y++, otau += 2, ntau += 2, dx += 160) {
		if (otau[0] != 640) {
			di = (unsigned)otau[0] >> 2;
			cx = ((unsigned)ntau[0] >> 2) - di;
			if ((int)cx >= 0)
				for (di += dx; cx > 0; cx--, di++)
					vga_write(di & 0xffff, 0);
			di = (unsigned)ntau[1] >> 2;
			cx = ((unsigned)otau[1] >> 2) - di;
			if ((int)cx >= 0)
				for (di += dx + 1; cx > 0; cx--, di++)
					vga_write(di & 0xffff, 0);
		}
		otau[0] = 640;
		otau[1] = 0;
	}
	ntau -= 2 * 135;
	for (y = 0, di = vm; y < 134; y++, ntau += 2, di += 160) {
		unsigned bx = (ntau[0] - 1) & 0xffff;

		vga_outpw(0x3c4, 0x02 | end_mask[bx & 3] << 8);
		vga_write((di + (bx >> 2)) & 0xffff, 0);
		bx = (ntau[1] + 1) & 0xffff;
		vga_outpw(0x3c4, 0x02 | start_mask[bx & 3] << 8);
		vga_write((di + (bx >> 2)) & 0xffff, 0);
	}
}

static void clear(void)
{
	int *otau = &clrtau[(clrptr - 3) & 7][0][0];
	int *ntau = &clrtau[clrptr][0][0];

	clrptr = (clrptr + 1) & 7;
	do_clear(vmem, otau, ntau);
}

/* VECT.C */
static unsigned char fpal[768];

static const struct { int x, y, z; } pnt0[8] = {
	{ 125, 125, 125 }, { 125, -125, 125 }, { -125, -125, 125 },
	{ -125, 125, 125 }, { 125, 125, -125 }, { 125, -125, -125 },
	{ -125, -125, -125 }, { -125, 125, -125 }
};
static struct { int xx, yy, zz, xxx, yyy; } point[8];
static const struct { int p1, p2, p3, p4, color; } pg[6] = {
	{ 1, 2, 3, 0, 0 }, { 7, 6, 5, 4, 0 }, { 0, 4, 5, 1, 1 },
	{ 1, 5, 6, 2, 2 }, { 2, 6, 7, 3, 1 }, { 3, 7, 4, 0, 2 }
};
static int ptodraw[6];
static int polys;
static int light_src[6], lls[6];

static int cxx, cxy, cxz, cyx, cyy, cyz, czx, czy, czz;
static int kx, ky, kz, dis = 320, tx, ty = -50;
static int ls_kx, ls_ky, ls_x, ls_y, ls_z = 128;
static int page;
static int frames;

/* SPLINE.ASM: the path's 8 values at position (256 a point) */
static void getspl(int where)
{
	const short *p = rata + (where >> 8) * 8;
	const short *c = splinecoef + (where & 255);
	int v[8], i;

	for (i = 0; i < 8; i++) {
		int32_t s = p[3 * 8 + i] * c[0] + p[2 * 8 + i] * c[256] +
			p[1 * 8 + i] * c[512] + p[0 * 8 + i] * c[768];

		v[i] = (short)((uint32_t)s >> 15);
	}
	tx = v[0]; ty = v[1]; dis = v[2];
	kx = v[3]; ky = v[4]; kz = v[5];
	ls_kx = v[6]; ls_ky = v[7];
}

/* (the long arithmetic, kept to 32 bits) */
static int sh22(int64_t v)
{
	return (short)((int32_t)v >> 22);
}

static void count_const(void)
{
	cxx = sh22((int64_t)CY * CZ);
	cxy = sh22((int64_t)CY * SZ);
	cxz = (short)(-(int32_t)SY >> 7);
	cyx = sh22((int32_t)(((((int64_t)SX * CZ) + 16384) >> 15) * SY -
						(int64_t)CX * SZ));
	cyy = sh22((int32_t)(((((int64_t)SX * SY) + 16384) >> 15) * SZ +
						(int64_t)CX * CZ));
	cyz = sh22((int64_t)CY * SX);
	czx = sh22((int32_t)(((((int64_t)CX * CZ) + 16384) >> 15) * SY +
						(int64_t)SX * SZ));
	czy = sh22((int32_t)(((((int64_t)CX * SY) + 16384) >> 15) * SZ -
						(int64_t)SX * CZ));
	czz = sh22((int64_t)CY * CX);
}

/* a row of the matrix applied to a point, in 16 bits as the original */
static int dot(int x, int y, int z, int cx, int cy, int cz)
{
	return (short)((((short)(x * cx) >> 1) + ((short)(y * cy) >> 1) +
						((short)(z * cz) >> 1)) >> 7);
}

static void rotate(void)
{
	int a, x, y, z, xx, yy, zz;

	for (a = 0; a < 8; a++) {
		x = pnt0[a].x; y = pnt0[a].y; z = pnt0[a].z;
		point[a].xx = xx = dot(x, y, z, cxx, cxy, cxz) + tx;
		point[a].yy = yy = dot(x, y, z, cyx, cyy, cyz) + ty;
		point[a].zz = zz = dot(x, y, z, czx, czy, czz) + dis;
		point[a].xxx = (short)(xx * 256 / zz + 160 + 160);
		point[a].yyy = (short)(yy * 142 / zz + 66);
	}
}

/* PLZA.ASM shadepal: a face's 64 colors at shade/64 */
static void shadepal(unsigned char *fp, const unsigned char *pp, int shade)
{
	int a;

	for (a = 0; a < 192; a++)
		fp[a] = pp[a] * (shade & 0xff) >> 6;
}

static void sort_faces(void)
{
	int a = 0, c, x, y, z, p = 0;
	int32_t ax, ay, az, bx, by, bz, nx, ny, nz, s;

	while (a < 6) {
		x = point[pg[a].p1].xx;
		y = point[pg[a].p1].yy;
		z = point[pg[a].p1].zz;
		ax = point[pg[a].p2].xx - x;
		ay = point[pg[a].p2].yy - y;
		az = point[pg[a].p2].zz - z;
		bx = point[pg[a].p3].xx - x;
		by = point[pg[a].p3].yy - y;
		bz = point[pg[a].p3].zz - z;
		nx = ay * bz - az * by;
		ny = az * bx - ax * bz;
		nz = ax * by - ay * bx;		/* normal */
		s = -x * nx - y * ny - z * nz;	/* view vector . normal */
		if (s > 0) {
			a++;
			continue;
		}
		s = (ls_x * nx + ls_y * ny + ls_z * nz) / 250000 + 32;
		light_src[p] = s;
		c = pg[a].color;
		if (lls[p] != light_src[p]) {
			shadepal(&fpal[c * 64 * 3], &pal[c * 64 * 3], light_src[p]);
			lls[p] = light_src[p];
		}
		ptodraw[p++] = a++;
	}
	polys = p;
}

static void calculate(void)
{
	getspl(4 * 256 + frames * 4);
	kx &= 1023;
	ky &= 1023;
	kz &= 1023;
	ls_kx &= 1023;
	ls_ky &= 1023;
	ls_y = sinit[256 + ls_kx] >> 8;
	ls_x = (sinit[ls_kx] >> 8) * (sinit[ls_ky] >> 8) >> 7;
	ls_z = (sinit[ls_kx] >> 8) * (sinit[256 + ls_ky] >> 8) >> 7;
	count_const();
	rotate();
	sort_faces();
}

static void draw(void)
{
	int a, o = (page & 1) * 2;

	for (a = 0; a < polys; a++) {
		int f = ptodraw[a];

		do_poly(point[pg[f].p1].xxx + o, point[pg[f].p1].yyy,
			point[pg[f].p2].xxx + o, point[pg[f].p2].yyy,
			point[pg[f].p3].xxx + o, point[pg[f].p3].yyy,
			point[pg[f].p4].xxx + o, point[pg[f].p4].yyy,
			pg[f].color, frames & 63);
	}
}

/* draw into one page and show the one drawn two frames ago; on even
   pages panned 2 pixels, against the faces drawn 2 pixels on (draw) */
static void swappage(void)
{
	static const unsigned at[3] = { 0x0000, 0x5500, 0xaa00 };

	page = (page + 1) % 6;
	vmem = at[page % 3];
	cop_start = at[(page + 2) % 3] + 40;
	cop_scrl = page & 1 ? 0 : 4;
}

/* TWEAK.ASM */
static void tw_opengraph(void)
{
	unsigned a;

	vga_outpw(0x3c4, 0x0f02);
	for (a = 0; a < 0x10000; a++)	/* clear vmem */
		vga_write(a, 0);
	vga_outpw(0x3d4, 0x0209);	/* 134 y */
	vga_outpw(0x3d4, 0x5013);	/* 640 wide */
}

/* after the part's start (main.c): the cube until just before the +++ */
void plzcube_vga(void)
{
	int a;

	/* the mode the plasma left: unchained, byte addressed, no split */
	vga_setmode(0x13);
	vga_outpw(0x3c4, 0x0604);
	vga_outpw(0x3d4, 0x0014);
	vga_outpw(0x3d4, 0xe317);
	vga_setcopper(1, copper1);
	vga_setcopper(2, copper2);
	initvect();

	tw_opengraph();
	while (dis_musplus() < 13 && !dis_exit())
		vga_poll();
	frame_count = 0;
	while (!dis_exit()) {
		a = dis_musplus();
		if (a >= -4 && a < 0)
			break;
		swappage();
		while (frame_count < 1)
			vga_frame();
		frames += frame_count;
		frame_count = 0;
		cop_pal = fpal;
		do_pal = 1;
		calculate();
		draw();
		clear();
	}
	vga_setcopper(1, NULL);
	vga_setcopper(2, NULL);
}
