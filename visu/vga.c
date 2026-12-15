/*
 * VISU on the VGA (-v, vga_look()): the video routines and the polygon
 * drawing as AVID.ASM, AVIDM1.ASM, ADRAW.ASM, ADRAWCLP.ASM and
 * AVIDFILL.ASM did them, into common/vga.c's planes: 320x200 unchained,
 * four pages of 16 KB, the polygons clipped in 2.14 fixed point, their
 * edges walked in 16.16 and filled leaving out the rightmost pixel, the
 * gouraud ones in steps of 1, 2 or 4 pixels by how fast the color runs.
 *
 * The vertices come rotated and projected in floating point (acalc.c);
 * here they are made the integers the original's were.
 */

#include <string.h>
#include "vga.h"
#include "c.h"
#include "cd.h"
#include "visuvga.h"

#define ROWLEN	80
#define MAXV	64	/* vertices in a polygon while clipping */

static unsigned vramoff;	/* the page drawn to (vid_setswitch) */

int	calclight(int flags, nlist *normal);	/* adraw.c */

/* 320x200x256 unchained (tweak320x200), DAC and memory cleared */
static void tweak320x200(void)
{
	int a;

	vga_setmode(0x13);
	vga_outp(0x3c8, 0);
	for (a = 0; a < 768; a++)
		vga_outp(0x3c9, 0);
	vga_outp(0x3c4, 4);
	vga_outp(0x3c5, (vga_inp(0x3c5) & ~0x08) | 0x04);
	vga_outp(0x3ce, 5);
	vga_outp(0x3cf, vga_inp(0x3cf) & ~0x10);
	vga_outp(0x3ce, 6);
	vga_outp(0x3cf, vga_inp(0x3cf) & ~0x02);
	vga_outp(0x3d4, 0x14);
	vga_outp(0x3d5, vga_inp(0x3d5) & ~0x40);
	vga_outp(0x3d4, 0x17);
	vga_outp(0x3d5, vga_inp(0x3d5) | 0x40);
	memset(vga_mem, 0, sizeof vga_mem);
}

/* m1_init (mode 1, tweak) and m11_init/m1o_init (3, 11: the mode as it
   is) */
void visu_vga_init(int mode)
{
	vramoff = 0;
	if (mode == 1)
		tweak320x200();
	vga_outpw(0x3c4, 0x0f02);
	projclipz[CLIPMIN] = 256;
	projclipz[CLIPMAX] = 1000000000;
	projclipx[CLIPMIN] = 0;
	projclipx[CLIPMAX] = 319;
	projclipy[CLIPMIN] = 0;
	projclipy[CLIPMAX] = 199;
	projmulx = 250;
	projmuly = 220;
	projaddx = 160;
	projaddy = 100;
	projaspect = 225;
}

void visu_vga_setswitch(int a, int b)
{
	if (a != -1)
		vramoff = (a << 14) & 0xffff;
	if (b != -1)
		vga_outpw(0x3d4, 0x0c | ((b << 14) & 0xff00));
}

/* vid_setpal: at the next retrace */
void visu_vga_setpal(const char *pal)
{
	vga_frame();
	memcpy(vga_dac, pal, 768);
}

/* the page in color c (m1_clear 0 and 9) */
void visu_vga_clear(int c)
{
	int p;

	for (p = 0; p < 4; p++)
		memset(vga_mem[p] + vramoff, c, 16000);
}

/* the page from a planar picture, 16000 bytes a plane (m1_clear 2) */
void visu_vga_clearbg(const char *bg)
{
	int p;

	for (p = 0; p < 4; p++)
		memcpy(vga_mem[p] + vramoff, bg + p * 16000, 16000);
}

/* ---- polygons (poly1/poly2 of ADRAW.ASM) ---- */

struct vpoly {
	int	sides;
	int	x[MAXV + 1], y[MAXV + 1];	/* [0] is the slot before the first */
	unsigned short gr[MAXV + 1];		/* gouraud color, 8.8 */
	int	vx[MAXV + 1];			/* index of the rotated vertex */
};
#define X(p, i)	((p)->x[(i) + 1])
#define Y(p, i)	((p)->y[(i) + 1])
#define GR(p, i) ((p)->gr[(i) + 1])
#define VX(p, i) ((p)->vx[(i) + 1])

static int gouraud;	/* newclipprog: interpolate the colors too */

/* add a vertex unless it is where the last one is (NEWCLIPCOPY,
   ZCLIPADDVISVX, ZCLIPADDVX) */
static void addvx(struct vpoly *d, int *n, int x, int y, unsigned short gr)
{
	if (d->x[*n] == x && d->y[*n] == y)
		return;
	if (*n >= MAXV)
		return;
	(*n)++;
	d->x[*n] = x;
	d->y[*n] = y;
	d->gr[*n] = gr;
}

/* NEWCLIPCALC: where the edge from vertex l (last) to c (current) crosses
   bound on the clipped coordinate; returns the other coordinate */
static void clipcalc(struct vpoly *s, int c, int l, int bound, int clipy,
		     struct vpoly *d, int *n)
{
	int c1, o1, c2, o2, s1, s2, t, o;
	short gr;

	if (clipy) {
		c1 = Y(s, c); o1 = X(s, c); c2 = Y(s, l); o2 = X(s, l);
	} else {
		c1 = X(s, c); o1 = Y(s, c); c2 = X(s, l); o2 = Y(s, l);
	}
	s1 = c; s2 = l;
	if (c1 >= c2) {
		t = c1; c1 = c2; c2 = t;
		t = o1; o1 = o2; o2 = t;
		s1 = l; s2 = c;
	}
	/* t = (bound - c1) / (c2 - c1) in .14 */
	t = (short)((((int)(short)(bound - c1)) << 14) / (short)(c2 - c1));
	o = (short)((((short)(o2 - o1) * t) >> 14) + o1);
	if (clipy) {
		if (d->x[*n] == o && d->y[*n] == bound)
			return;
	} else {
		if (d->x[*n] == bound && d->y[*n] == o)
			return;
	}
	if (*n >= MAXV)
		return;
	(*n)++;
	if (clipy) {
		d->x[*n] = o;
		d->y[*n] = bound;
	} else {
		d->x[*n] = bound;
		d->y[*n] = o;
	}
	gr = GR(s, s1);
	if (gouraud)
		d->gr[*n] = (unsigned short)(gr +
			(((short)(GR(s, s2) - gr) * t) >> 14));
}

/* newclipup/down/left/right: side 0 up, 1 down, 2 left, 3 right */
static void newclip_side(struct vpoly *s, struct vpoly *d, int side)
{
	int clipy = side < 2;
	int bound = side == 0 ? projclipy[CLIPMIN] : side == 1 ?
		projclipy[CLIPMAX] : side == 2 ? projclipx[CLIPMIN] :
		projclipx[CLIPMAX];
	int count = s->sides + 1, cur = 0, last, n = 0;
#define COORD(i) (clipy ? Y(s, i) : X(s, i))
#define VISIBLE(i) (side & 1 ? COORD(i) <= bound : COORD(i) >= bound)
	/* "hidden" for the loops: strictly out, and visible-loop: in */
#define NEXT() do { last = cur; if (--count < 1) goto done; \
		cur = count == 1 ? 0 : cur + 1; } while (0)

	d->x[0] = 0x7fff;
	d->y[0] = 0x7fff;
	if (VISIBLE(0))
		goto vis;
	for (;;) {
		/* last point hidden */
		do {
			NEXT();
		} while (side & 1 ? COORD(cur) >= bound : COORD(cur) <= bound);
		clipcalc(s, cur, last, bound, clipy, d, &n);
vis:
		/* last point visible */
		do {
			addvx(d, &n, X(s, cur), Y(s, cur), GR(s, cur));
			NEXT();
		} while (VISIBLE(cur));
		clipcalc(s, cur, last, bound, clipy, d, &n);
	}
done:
	d->sides = n;
#undef COORD
#undef VISIBLE
#undef NEXT
}

/* clipnear: against z = projclipz[CLIPMIN], the crossings projected as
   calc_project does; returns their visibility flags */
static int clipnear(struct vpoly *s, struct vpoly *d, fvlist *v)
{
	float zc = (float)projclipz[CLIPMIN];
	int count = s->sides + 1, cur = 0, n = 0, vf = 0;
	int bx = VX(s, 0), bp;
#define NEXT() do { bp = bx; if (--count < 1) goto done; \
		cur = count == 1 ? 0 : cur + 1; bx = VX(s, cur); } while (0)

	d->x[0] = 0x7fff;
	d->y[0] = 0x7fff;
	if (v[bx].z >= zc)
		goto vis;
	for (;;) {
		do {
			NEXT();
		} while (v[bx].z <= zc);
		goto clip;
vis:
		do {
			addvx(d, &n, X(s, cur), Y(s, cur), GR(s, cur));
			NEXT();
		} while (v[bx].z >= zc);
clip:
		{
			fvlist *f = &v[bx], *o = &v[bp], *t;
			float k, x, y;
			int ix, iy;

			if (f->z <= o->z) {
				t = f; f = o; o = t;
			}
			/* f is the farther */
			k = (f->z - zc) / (f->z - o->z);
			x = f->x + (o->x - f->x) * k;
			y = f->y + (o->y - f->y) * k;
			iy = (int)(y * projmuly / zc) + projaddy;
			ix = (int)(x * projmulx / zc) + projaddx;
			if (iy > projclipy[CLIPMAX]) vf |= VF_DOWN;
			if (iy < projclipy[CLIPMIN]) vf |= VF_UP;
			if (ix > projclipx[CLIPMAX]) vf |= VF_RIGHT;
			if (ix < projclipx[CLIPMIN]) vf |= VF_LEFT;
			/* the color of the vertex before */
			addvx(d, &n, ix, iy, d->gr[n]);
		}
		if (v[bx].z >= zc)
			goto vis;
	}
done:
	d->sides = n;
	return vf;
#undef NEXT
}

/* ---- the fill (poly_nrm/poly_grd and drawfill_nrm/drawfill_grd) ---- */

static void pset(int x, int y, int c)
{
	vga_mem[x & 3][(vramoff + y * ROWLEN + (x >> 2)) & 0xffff] =
		(unsigned char)c;
}

static unsigned short afilldiv(int n)
{
	return n < 2 ? 0xffff : (unsigned short)(65536 / n);
}

/* one gouraud span: left..right inclusive, colors c1 (left) and c2 */
static void span_grd(int y, int left, int right, unsigned short c1,
		     unsigned short c2)
{
	int lefts, x0, cx, i;
	short dx, diff;
	unsigned short v;

	if (!(right & 1))
		pset(right, y, c2 >> 8);
	if (left & 1)
		pset(left, y, c1 >> 8);
	lefts = (left + 1) >> 1;
	cx = ((right - 1) >> 1) - lefts + 1;	/* 2 pixel blocks */
	if (cx <= 0)
		return;
	x0 = lefts * 2;
	diff = (short)(c1 - c2);
	if (diff >= 0)
		dx = (short)(((unsigned)(unsigned short)diff * afilldiv(cx)) >> 16);
	else
		dx = (short)-(short)(((unsigned)(unsigned short)-diff *
			afilldiv(cx)) >> 16);
	if (dx >= 128 || dx <= -128) {
		if (dx >= 400 || dx <= -400) {
			/* 1 pixel accuracy */
			short d = dx >> 1;
			for (i = 0; i < 2 * cx; i++) {
				v = (unsigned short)(c2 + (2 * cx - i) * d);
				pset(x0 + i, y, v >> 8);
			}
			return;
		}
	} else if (cx >= 4) {
		/* 4 pixel accuracy */
		short d = dx * 2;
		int n = cx / 2 + 1;
		for (i = 0; i < 2 * cx; i++) {
			int z = ((x0 + i) >> 2) - (x0 >> 2);
			v = (unsigned short)(c2 + (n - 1 - z) * d);
			pset(x0 + i, y, v >> 8);
		}
		return;
	}
	/* 2 pixel accuracy */
	for (i = 0; i < cx; i++) {
		v = (unsigned short)(c2 + (cx - i) * dx);
		pset(x0 + 2 * i, y, v >> 8);
		pset(x0 + 2 * i + 1, y, v >> 8);
	}
}

struct edge {
	int	x, xa;		/* 16.16 */
	unsigned short c, ca;	/* 8.8 */
};

static void sidecalc(struct edge *e, struct vpoly *p, int fr, int to, int h)
{
	int xs = (X(p, fr) << 16) | 32768;
	int xt = (X(p, to) << 16) | 32768;

	e->x = xs;
	e->xa = (int)(((long long)xt - xs) / h);
	e->c = GR(p, fr);
	e->ca = (unsigned short)((short)(GR(p, to) - GR(p, fr)) / h);
}

static void poly_fill(struct vpoly *p, int grd, int color)
{
	int n = p->sides, i, top = 0, ymin, ymax, cury, y;
	int l, r, lhig = 0, rhig = 0, cnt;
	struct edge le = { 0 }, re = { 0 };

	ymin = ymax = Y(p, 0);
	for (i = 1; i < n; i++) {
		if (Y(p, i) > ymax)
			ymax = Y(p, i);
		if (Y(p, i) < ymin) {
			ymin = Y(p, i);
			top = i;
		}
	}
	if (ymin == ymax)
		return;
	cury = y = ymin;
	l = r = top;
	for (;;) {
		if (Y(p, l) == cury) {
			int b;
			for (;;) {
				b = l == 0 ? n - 1 : l - 1;
				if (Y(p, b) < Y(p, l))
					return;	/* turned upwards: done */
				if (Y(p, b) != Y(p, l))
					break;
				l = b;
			}
			lhig = Y(p, b) - Y(p, l);
			sidecalc(&le, p, l, b, lhig);
			l = b;
		}
		if (Y(p, r) == cury) {
			int b;
			for (;;) {
				b = r == n - 1 ? 0 : r + 1;
				if (Y(p, b) < Y(p, r))
					return;
				if (Y(p, b) != Y(p, r))
					break;
				r = b;
			}
			rhig = Y(p, b) - Y(p, r);
			sidecalc(&re, p, r, b, rhig);
			r = b;
		}
		cnt = lhig < rhig ? lhig : rhig;
		lhig -= cnt;
		rhig -= cnt;
		cury += cnt;
		for (; cnt > 0; cnt--, y++) {
			int lx, rx;
			unsigned short lc, rc;

			le.c += le.ca;
			re.c += re.ca;
			le.x += le.xa;
			re.x += re.xa;
			lx = (short)(le.x >> 16);
			rx = (short)(re.x >> 16);
			lc = le.c;
			rc = re.c;
			if (lx == rx)
				continue;
			if (lx < rx) {
				int t = lx; lx = rx; rx = t;
				t = lc; lc = rc; rc = (unsigned short)t;
			}
			/* rx..lx-1: the rightmost pixel isn't filled; the
			   colors: rc at rx, lc at the right */
			lx--;
			if (grd) {
				span_grd(y, rx, lx, rc, lc);
			} else {
				int x;
				for (x = rx; x <= lx; x++)
					pset(x, y, color);
			}
		}
	}
}

/* ---- _draw_polylist ---- */

static int ivf(int ix, int iy, int vf)
{
	vf &= VF_NEAR | VF_FAR;
	if (iy > projclipy[CLIPMAX]) vf |= VF_DOWN;
	if (iy < projclipy[CLIPMIN]) vf |= VF_UP;
	if (ix > projclipx[CLIPMAX]) vf |= VF_RIGHT;
	if (ix < projclipx[CLIPMIN]) vf |= VF_LEFT;
	return vf;
}

void visu_vga_draw_polylist(polylist *l, polydata *d, fvlist *v, pvlist *pv,
			    nlist *n, int f)
{
	static struct vpoly p1, p2;
	int i;

	if (!(f & F_VISIBLE))
		return;
	for (l += 2; *l; l++) {
		unsigned char *si = (unsigned char *)&d[(unsigned short)*l];
		short *sw = (short *)si;
		int sides = si[0], flags, color, dl = 0, dh = 0xff;
		nlist *np;
		struct vpoly *s = &p1;

		flags = (si[1] << 8) & (f | 0x0f00);
		if (sw[1] == -1)	/* color and reserved: culled */
			continue;
		np = &n[sw[2]];
		if (!(flags & F_2SIDE)) {
			fvlist *vp = &v[(unsigned short)sw[3]];
			if (np->x * vp->x + np->y * vp->y + np->z * vp->z >= 0)
				continue;
		}
		if (flags & F_GOURAUD)
			color = si[2];
		else
			color = (si[2] + calclight(flags, np)) & 0xff;
		if (sides > MAXSIDES)
			sides = MAXSIDES;
		p1.sides = sides;
		for (i = 0; i < sides; i++) {
			int k = (unsigned short)sw[3 + i];
			pvlist *pp = &pv[k];
			int ix = projaddx + (int)(pp->x - projaddx);
			int iy = projaddy + (int)(pp->y - projaddy);
			int vf = ivf(ix, iy, pp->vf);

			VX(&p1, i) = k;
			X(&p1, i) = ix;
			Y(&p1, i) = iy;
			dh &= vf;
			dl |= vf;
		}
		if (dh)
			continue;	/* all out on one side */
		if (flags & F_GOURAUD) {
			for (i = 0; i < sides; i++) {
				int c = calclight(flags,
					&n[v[VX(&p1, i)].normal]);
				GR(&p1, i) = (unsigned short)
					(((c + color) & 0xff) << 8);
			}
		}
		if (dl) {
			struct vpoly *t = &p2;
			gouraud = (flags & F_GOURAUD) != 0;
			if (dl & VF_NEAR) {
				dl |= clipnear(s, t, v);
				s = t; t = &p1;
			}
			if ((dl & VF_UP) && s->sides) {
				newclip_side(s, t, 0);
				t = s; s = s == &p1 ? &p2 : &p1;
			}
			if ((dl & VF_DOWN) && s->sides) {
				newclip_side(s, t, 1);
				t = s; s = s == &p1 ? &p2 : &p1;
			}
			if ((dl & VF_LEFT) && s->sides) {
				newclip_side(s, t, 2);
				t = s; s = s == &p1 ? &p2 : &p1;
			}
			if ((dl & VF_RIGHT) && s->sides) {
				newclip_side(s, t, 3);
				t = s; s = s == &p1 ? &p2 : &p1;
			}
			if (!s->sides)
				continue;
		}
		poly_fill(s, (flags & F_GOURAUD) != 0, color);
	}
}
