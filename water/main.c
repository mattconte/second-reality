/*
 * RAYSCRL, the sword text scrolling over the raytraced spheres: the
 * picture fades in, then the text (MIEKKA.SCI, 400x35) scrolls across,
 * refracted through the spheres by three position tables (WAT1-3.DAT, a
 * third of a pixel apart); where the text is clear the picture shows.
 * WATER/DEMO.PAS with its ROUTINES.ASM on the VGA of common/vga.c
 * (mode 13h). Drawn with OpenGL from the VGA's DAC and the text's place
 * (present_gl, gl.c), or with -v as the VGA shows it.
 */

#include <stdio.h>
#include <string.h>
#include "dis.h"
#include "graphics.h"
#include "vga.h"
#include "rayscrl.h"

#define FBUFW	158
#define FBUFH	34

static unsigned char tausta[64778];	/* BKG.CLX: header, palette, picture */
static unsigned char miekka[14778];	/* MIEKKA.SCI */
static unsigned char wat[3][27818];	/* WAT1-3.DAT */
static const char *watname[3] = { "wat1.bin", "wat2.bin", "wat3.bin" };
static const size_t watsize[3] = { 23096, 23034, 27818 };

static unsigned char tmppal[769], pal[769];
static unsigned char font[400 * 35 + 1];
static unsigned char fbuf[FBUFW * FBUFH + 1];

/* For OpenGL: the columns the text has scrolled, and its place as last
   drawn (those and the table's thirds) */
static int shifted;
static float place;

static void present_gl(void)
{
	rayscrl_gl_draw(vga_dac, place);
	swap_buffers();
}

static void setrgb(int c, int r, int g, int b)
{
	vga_outp(0x3c8, c);
	vga_outp(0x3c9, r);
	vga_outp(0x3c9, g);
	vga_outp(0x3c9, b);
}

/* ROUTINES.ASM putrouts1: for each text pixel, a count and the screen
   offsets it covers; each gets the text's pixel, or the picture's where
   the text is 0 */
static void putrouts1(const unsigned char *pos)
{
	int i, n;

	for (i = 0; i < FBUFW * FBUFH; i++) {
		n = pos[0] | pos[1] << 8;
		pos += 2;
		for (; n > 0; n--, pos += 2) {
			unsigned di = pos[0] | pos[1] << 8;

			vga_write(di, fbuf[i] ? fbuf[i] : tausta[di]);
		}
	}
}

static void scr(int pos)
{
	putrouts1(wat[pos]);
	place = shifted + pos / 3.0f;
}

/* (the original's loop over pf 0 to 3 steps the next color's red too) */
static void fade(int up)
{
	int x, pf;

	for (x = 0; x < 256; x++) {
		setrgb(x, pal[x * 3 + 0], pal[x * 3 + 1], pal[x * 3 + 2]);
		for (pf = 0; pf <= 3; pf++) {
			unsigned char *p = &pal[x * 3 + pf];

			if (up ? *p < tmppal[x * 3 + pf] : *p > tmppal[x * 3 + pf])
				*p += up ? 1 : -1;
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
		fprintf(stderr, "rayscrl: can't read %s\n", name);
		return -1;
	}
	return 0;
}

int main(int argc, char **argv)
{
	int x, y, a, co, row, sss = 0, scp, fadeout, fp = 0, quit;

	if (load("bkg.bin", tausta, sizeof tausta) < 0 ||
	    load("miekka.bin", miekka, sizeof miekka) < 0)
		return 1;
	for (a = 0; a < 3; a++)
		if (load(watname[a], wat[a], watsize[a]) < 0)
			return 1;
	if (init_graphics("Rayscrl", argc, argv) < 0) {
		fprintf(stderr, "Can't init graphics\n");
		return 1;
	}

	vga_setmode(0x13);
	dis_partstart();
	/* in the demo, after the +++ at order 87 */
	dis_music(1, 88, 0);

	while (dis_musplus() < 0 && !dis_exit())
		vga_poll();
	dis_muspos(&co, &row);

	memset(fbuf, 0, sizeof fbuf);
	memcpy(pal, miekka + 10, 768);
	memcpy(font, miekka + 778, 400 * 34);

	for (x = 0; x < 256; x++)
		setrgb(x, 0, 0, 0);
	memmove(tausta, tausta + 778, 64000);
	vga_outpw(0x3c4, 0x0f02);
	for (x = 0; x < 64000; x++)
		vga_write(x, tausta[x]);
	if (!vga_look()) {
		const unsigned char *pos[3] = { wat[0], wat[1], wat[2] };

		rayscrl_gl_init(tausta, miekka + 10, font, pos, watsize);
		vga_set_present(present_gl);
	}

	memcpy(tmppal, pal, 768);
	memset(pal, 0, 768);
	for (y = 0; y <= 63 * 2 && !dis_exit(); y++) {
		vga_frame();
		if (y & 1)
			fade(1);
		scr(sss);
		sss = sss == 2 ? 0 : sss + 1;
	}

	/* to row 16 of the next order */
	while (!dis_exit()) {
		dis_muspos(&a, &row);
		if (a != co && row >= 16)
			break;
		vga_poll();
	}

	sss = 0;
	scp = 0;
	quit = 0;
	fadeout = 0;
	memset(tmppal, 0, 768);
	do {
		vga_frame();
		if (dis_musplus() == -11)
			fadeout = 1;
		if (fadeout) {
			if (fp == 64)
				quit = 1;
			else
				fp++;
			fade(0);
		}
		scr(sss);
		if (sss == 2) {
			sss = 0;
			memmove(fbuf, fbuf + 1, sizeof fbuf - 1);
			shifted++;
			for (x = 0; x <= 33; x++)
				fbuf[FBUFW + x * FBUFW] = font[x * 400 + scp];
			if (scp < 390)
				scp++;
		} else
			sss++;
	} while (!dis_exit() && !quit);
	vga_set_present(NULL);
	return 0;
}
