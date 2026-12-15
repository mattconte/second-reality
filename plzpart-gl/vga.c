/*
 * PLZPART with -v, as PLZ.C drew it on the VGA of common/vga.c (with
 * ASMYT.ASM's plzline, COPPER.ASM and TWEAK.ASM's tw_opengraph2): a 384 wide, 400 line tweak mode, the plasma's 280 lines
 * below the split at line 60. Two plasmas, k and l, go in a checkerboard:
 * planes 0 and 2 of a line get one, 1 and 3 the other, the next line the
 * other way round. Each retrace the copper moves both (moveplz) and
 * alternates the split between lines 60 and 61 and the panning between 2
 * pixels and none (pompota), so the two blend as the screen flickers.
 * The drops (do_drop) slide the plasma down past the bottom with the
 * split, and the palettes fade in in 8.8 fixed point. The sine tables
 * are PSINI.INC, LSINI4.INC and LSINI16.INC, as plztab.bin.
 */

#include <stdio.h>
#include <string.h>
#include "graphics.h"
#include "../dis/dis.h"
#include "vga.h"

#define MAXY 280

/* ASMYT.ASM's segment: psini (bytes), lsini4 and lsini16 (words), the
   offsets wrapping in 64 KB as the code's did */
static unsigned char poro[65536];
#define PSINI 0
#define LSINI4 16384
#define LSINI16 32768

static int peekw(unsigned offset)
{
	return poro[offset & 0xffff] | poro[(offset + 1) & 0xffff] << 8;
}

static const char ptau[256] =
#include "ptau.pre"
;

static short pals[6][768];
static int curpal;
static const int timetable[10] = {
	64*6*2-45, 64*6*4-45, 64*6*5-45, 64*6*6-45, 64*6*7+90, 0
};
static int ttptr;

static int l1 = 1000, l2 = 2000, l3 = 3000, l4 = 4000;
static int k1 = 3500, k2 = 2300, k3 = 3900, k4 = 3670;
static int il1 = 1000, il2 = 2000, il3 = 3000, il4 = 4000;
static int ik1 = 3500, ik2 = 2300, ik3 = 3900, ik4 = 3670;

static const int inittable[10][8] = {
	{ 1000, 2000, 3000, 4000, 3500, 2300, 3900, 3670 },
	{ 1000, 2000, 4000, 4000, 1500, 2300, 3900, 1670 },
	{ 3500, 1000, 3000, 1000, 3500, 3300, 2900, 2670 },
	{ 1000, 2000, 3000, 4000, 3500, 2300, 3900, 3670 },
	{ 1000, 2000, 3000, 4000, 3500, 2300, 3900, 3670 },
	{ 1000, 2000, 3000, 4000, 3500, 2300, 3900, 3670 }
};

/* COPPER.ASM */
static volatile int frame_count;
static int cop_drop, do_pal, cop_start, cop_scrl, cop_plz = 1;
static const unsigned char *cop_pal;
static unsigned char fadepal[768 * 2];	/* the palette, then the 8.8 fractions */
static const short *cop_fadepal;
static int dtau[65];
static int pompi;

static void set_linecompare(int lc)
{
	vga_outpw(0x3d4, 0x18 | (lc & 0xff) << 8);
	vga_outpw(0x3d4, 0x07 | ((lc >> 8 << 4 & 0x10) | 0x0f) << 8);
}

static void copper1(void)
{
	vga_outpw(0x3d4, 0x0d | (cop_start & 0xff) << 8);
	vga_outpw(0x3d4, 0x0c | (cop_start & 0xff00));
	vga_outp(0x3c0, 0x33);
	vga_outp(0x3c0, cop_scrl);
}

static void pompota(void)
{
	cop_scrl = 4;
	set_linecompare(0x3c);
	if (++pompi & 1) {
		cop_scrl = 0;
		set_linecompare(0x3d);
	}
}

static void moveplz(void)
{
	k1 = (k1 - 3) & 4095;
	k2 = (k2 - 2) & 4095;
	k3 = (k3 + 1) & 4095;
	k4 = (k4 + 2) & 4095;
	l1 = (l1 - 1) & 4095;
	l2 = (l2 - 2) & 4095;
	l3 = (l3 + 2) & 4095;
	l4 = (l4 + 3) & 4095;
}

static void initpparas(void)
{
	l1 = il1; l2 = il2; l3 = il3; l4 = il4;
	k1 = ik1; k2 = ik2; k3 = ik3; k4 = ik4;
}

static void do_drop(void)
{
	int i;

	if (++cop_drop <= 64) {
		set_linecompare(dtau[cop_drop]);
		return;
	}
	if (cop_drop >= 256 || (cop_drop < 128 && cop_drop > 64 + 32)) {
		cop_drop = 0;
		return;
	}
	cop_pal = fadepal;
	do_pal = 1;
	if (cop_drop == 65) {
		set_linecompare(400);
		initpparas();
		return;
	}
	set_linecompare(0x3c);
	/* each color += its step, 8.8: the fraction, then its carry */
	for (i = 0; i < 768; i++) {
		unsigned v = fadepal[i] << 8 | fadepal[768 + i];

		v += (unsigned short)cop_fadepal[i];
		fadepal[i] = v >> 8;
		fadepal[768 + i] = v;
	}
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
	if (cop_plz) {
		pompota();
		moveplz();
	}
	if (cop_drop)
		do_drop();
}

/* ASMYT.ASM: setplzparas and plzline, a line's 84 bytes into the planes
   the map mask selects, from vseg's offset on. setplzparas patches each
   instruction's whole displacement, so the ccc*32 and ccc*64 written in
   plzline's template don't count */
static int c1, c2, c3, c4;

static void setplzparas(int a, int b, int c, int d)
{
	c1 = a; c2 = b; c3 = c; c4 = d;
}

static void plzline(int y, unsigned offset)
{
	int ccc;

	for (ccc = 0; ccc < 84; ccc++) {
		int bx = peekw(LSINI16 + c2 * 2 + (80 - ccc) * 8 + y * 2);
		int v = poro[(PSINI + c1 + ccc * 8 + bx) & 0xffff];

		bx = peekw(LSINI4 + c4 * 2 + ccc * 32 + y * 2);
		v += poro[(PSINI + c3 + (80 - ccc) * 4 + bx + y * 2) & 0xffff];
		vga_write(offset + ccc, v);
	}
}

static void tw_setrgbpalette(int c, int r, int g, int b)
{
	vga_outp(0x3c8, c);
	vga_outp(0x3c9, r);
	vga_outp(0x3c9, g);
	vga_outp(0x3c9, b);
}

static void init_plz(void)
{
	short *pptr;
	int a;

	/* tw_opengraph2, from mode 13h */
	vga_setmode(0x13);
	vga_outpw(0x3c4, 0x0604);	/* chain4 off */
	vga_outpw(0x3c4, 0x0f02);
	for (a = 0; a < 0x10000; a++)
		vga_write(a, 0);
	vga_outpw(0x3d4, 0x0014);	/* crtc long off */
	vga_outpw(0x3d4, 0xe317);	/* crtc byte on */
	vga_outpw(0x3d4, 0x0009);	/* 400 */
	vga_outpw(0x3d4, 0x3013);	/* 384 wide */

	cop_start = 96 * (682 - 400);
	set_linecompare(60);
	for (a = 0; a < 65; a++)
		dtau[a] = a * a / 4 * 43 / 128 + 60;
	vga_setcopper(1, copper1);
	vga_setcopper(2, copper2);
	for (a = 0; a < 256; a++)
		tw_setrgbpalette(a, 63, 63, 63);

	/* RGB */
	pptr = &pals[0][3];
	for (a = 1; a < 64; a++) *pptr++ = ptau[a], *pptr++ = ptau[0], *pptr++ = ptau[0];
	for (a = 0; a < 64; a++) *pptr++ = ptau[63-a], *pptr++ = ptau[0], *pptr++ = ptau[0];
	for (a = 0; a < 64; a++) *pptr++ = ptau[0], *pptr++ = ptau[0], *pptr++ = ptau[a];
	for (a = 0; a < 64; a++) *pptr++ = ptau[a], *pptr++ = ptau[0], *pptr++ = ptau[63-a];

	/* RB-black */
	pptr = &pals[1][3];
	for (a = 1; a < 64; a++) *pptr++ = ptau[a], *pptr++ = ptau[0], *pptr++ = ptau[0];
	for (a = 0; a < 64; a++) *pptr++ = ptau[63-a], *pptr++ = ptau[0], *pptr++ = ptau[a];
	for (a = 0; a < 64; a++) *pptr++ = ptau[0], *pptr++ = ptau[a], *pptr++ = ptau[63-a];
	for (a = 0; a < 64; a++) *pptr++ = ptau[a], *pptr++ = ptau[63], *pptr++ = ptau[a];

	/* RB-white */
	pptr = &pals[3][3];
	for (a = 1; a < 64; a++) *pptr++ = ptau[a], *pptr++ = ptau[0], *pptr++ = ptau[0];
	for (a = 0; a < 64; a++) *pptr++ = ptau[63], *pptr++ = ptau[a], *pptr++ = ptau[a];
	for (a = 0; a < 64; a++) *pptr++ = ptau[63-a], *pptr++ = ptau[63-a], *pptr++ = ptau[63];
	for (a = 0; a < 64; a++) *pptr++ = ptau[0], *pptr++ = ptau[0], *pptr++ = ptau[63];

	/* white */
	pptr = &pals[2][3];
	for (a = 1; a < 64; a++) *pptr++ = ptau[0]/2, *pptr++ = ptau[0]/2, *pptr++ = ptau[0]/2;
	for (a = 0; a < 64; a++) *pptr++ = ptau[a]/2, *pptr++ = ptau[a]/2, *pptr++ = ptau[a]/2;
	for (a = 0; a < 64; a++) *pptr++ = ptau[63-a]/2, *pptr++ = ptau[63-a]/2, *pptr++ = ptau[63-a]/2;
	for (a = 0; a < 64; a++) *pptr++ = ptau[0]/2, *pptr++ = ptau[0]/2, *pptr++ = ptau[0]/2;

	/* white II */
	pptr = &pals[4][3];
	for (a = 1; a < 75; a++) *pptr++ = ptau[63-a*64/75], *pptr++ = ptau[63-a*64/75], *pptr++ = ptau[63-a*64/75];
	for (a = 0; a < 106; a++) *pptr++ = 0, *pptr++ = 0, *pptr++ = 0;
	for (a = 0; a < 75; a++) *pptr++ = ptau[a*64/75]*8/10, *pptr++ = ptau[a*64/75]*9/10, *pptr++ = ptau[a*64/75];

	/* the first fades from white, the rest from black, in 32 steps */
	pptr = pals[0];
	for (a = 0; a < 768; a++, pptr++)
		*pptr = (*pptr - 63) * 2;
	for (a = 768; a < 768 * 5; a++, pptr++)
		*pptr *= 8;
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
		fprintf(stderr, "plzpart: can't read %s\n", name);
		return -1;
	}
	return 0;
}

/* PLZ.C's plz(). The original went on to a fourth plasma (2259 frames:
   after the cube has to start, with the +++ at order 67); the part ends
   with the third drop, as plzpart's main does */
int plz_vga(void)
{
	int y;

	if (load("plztab.bin", poro, 49152) < 0)
		return 1;

	while (dis_musplus() < 0 && !dis_exit())
		vga_poll();
	dis_setmframe(0);

	init_plz();
	/* the pompota's two screens, a retrace each, as the CRT blended
	   them */
	vga_blend(1);
	cop_drop = 128;
	cop_fadepal = pals[curpal++];

	frame_count = 0;
	while (!dis_exit()) {
		frame_count = 0;
		if (dis_getmframe() > timetable[ttptr]) {
			memset(fadepal, 0, 768);
			cop_drop = 1;
			cop_fadepal = pals[curpal++];
			ttptr++;
			il1 = inittable[ttptr][0];
			il2 = inittable[ttptr][1];
			il3 = inittable[ttptr][2];
			il4 = inittable[ttptr][3];
			ik1 = inittable[ttptr][4];
			ik2 = inittable[ttptr][5];
			ik3 = inittable[ttptr][6];
			ik4 = inittable[ttptr][7];
		}
		if (curpal == 4 && cop_drop > 64)
			break;

		vga_outpw(0x3c4, 0x0a02);
		setplzparas(k1, k2, k3, k4);
		for (y = 0; y < MAXY; y += 2)
			plzline(y, y * 96);
		setplzparas(l1, l2, l3, l4);
		for (y = 1; y < MAXY; y += 2)
			plzline(y, y * 96);

		vga_outpw(0x3c4, 0x0502);
		setplzparas(k1, k2, k3, k4);
		for (y = 1; y < MAXY; y += 2)
			plzline(y, y * 96);
		setplzparas(l1, l2, l3, l4);
		for (y = 0; y < MAXY; y += 2)
			plzline(y, y * 96);

		/* (drawn as fast as a 486 could, into the screen shown) */
		vga_frame();
	}
	cop_drop = 0;
	frame_count = 0;
	while (frame_count == 0 && !dis_exit())
		vga_frame();
	set_linecompare(500);
	cop_plz = 0;
	vga_setcopper(1, NULL);
	vga_setcopper(2, NULL);
	vga_blend(0);
	return 0;
}
