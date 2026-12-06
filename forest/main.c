/*
 * MNTSCRL, the text scrolling over the mountains: the hill picture fades
 * in, then the text (O2.SCI, 640x31) scrolls along the hillside, mapped
 * onto it by three position tables (POS1-3.DAT, a third of a pixel apart),
 * each text pixel added to the hill's under it. FOREST/READ2.PAS with its
 * ROUTINES.ASM on the VGA of common/vga.c (mode 13h). Drawn with OpenGL
 * from the VGA's DAC and the font's place (present_gl, gl.c), or with -v
 * as the VGA shows it.
 */

#include <stdio.h>
#include <string.h>
#include "dis.h"
#include "graphics.h"
#include "vga.h"
#include "mntscrl.h"

#define FONTW	237
#define FONTH	31

static unsigned char hback[64778];	/* HILLBACK.CLX: header, palette, picture */
static unsigned char o2[21258];		/* O2.SCI */
static unsigned char posi[3][25114];	/* POS1-3.DAT */
static const char *posname[3] = { "pos1.bin", "pos2.bin", "pos3.bin" };
static const size_t possize[3] = { 25088, 25064, 25114 };

static unsigned char pal[769];
static unsigned char fbuf[640 * 31 + 1];
static unsigned char font[FONTW * FONTH + 1];
static unsigned char fpal[769], tmppal[769];
static int scp;

/* For OpenGL: the text's levels (O2.SCI's 640x31), the columns the font
   has scrolled, and its place as last drawn (those and the table's
   thirds) */
static unsigned char levels[640 * 31];
static int shifted, texton;
static float place;

static void present_gl(void)
{
	mntscrl_gl_draw(vga_dac, place, texton);
	swap_buffers();
}

static void setrgb(int c, int r, int g, int b)
{
	vga_outp(0x3c8, c);
	vga_outp(0x3c9, r);
	vga_outp(0x3c9, g);
	vga_outp(0x3c9, b);
}

/* ROUTINES.ASM: for each text pixel, a count and the screen offsets it
   covers; each gets the hill's pixel plus the text's */
static void putrouts(const unsigned char *pos)
{
	const unsigned char *bg = hback;
	int i, n;

	for (i = 0; i < FONTW * FONTH; i++) {
		n = pos[0] | pos[1] << 8;
		pos += 2;
		for (; n > 0; n--, pos += 2) {
			unsigned di = pos[0] | pos[1] << 8;

			vga_write(di, (bg[di] + font[i]) & 0xff);
		}
	}
}

static void scr(int pos)
{
	int ff;

	putrouts(posi[pos]);
	texton = 1;
	place = shifted + pos / 3.0f;
	if (pos == 2) {
		shifted++;
		memmove(font, font + 1, FONTW * FONTH);
		for (ff = 0; ff <= 30; ff++)
			font[ff * FONTW + 236] = fbuf[ff * 640 + scp];
		if (scp < 639)
			scp++;
	}
}

static void setpal(int n)
{
	int x;

	for (x = 0; x < n; x++)
		setrgb(x, fpal[x * 3 + 0], fpal[x * 3 + 1], fpal[x * 3 + 2]);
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
		fprintf(stderr, "mntscrl: can't read %s\n", name);
		return -1;
	}
	return 0;
}

int main(int argc, char **argv)
{
	int x, y, a, sss, fadeout = 0, fp = 0, quit = 0;

	if (load("hillback.bin", hback, sizeof hback) < 0 ||
	    load("o2.bin", o2, sizeof o2) < 0)
		return 1;
	for (a = 0; a < 3; a++)
		if (load(posname[a], posi[a], possize[a]) < 0)
			return 1;
	if (init_graphics("Mntscrl", argc, argv) < 0) {
		fprintf(stderr, "Can't init graphics\n");
		return 1;
	}

	vga_setmode(0x13);
	dis_partstart();
	/* in the demo, after the +++ at order 41 */
	dis_music(1, 42, 1);

	for (x = 0; x <= 30; x++)
		memcpy(fbuf + x * 640, o2 + x * 640 + 778, 640);
	for (x = 0; x < (int)sizeof fbuf; x++)
		if (fbuf[x] > 0)
			fbuf[x] += 128;
	memcpy(pal, hback + 10, 768);
	memmove(hback, hback + 778, 64000);
	if (!vga_look()) {
		const unsigned char *pos[3] = { posi[0], posi[1], posi[2] };

		for (x = 0; x < 640 * 31; x++)
			levels[x] = fbuf[x] ? fbuf[x] - 128 : 0;
		mntscrl_gl_init(hback, pal, levels, pos, possize);
		vga_set_present(present_gl);
	}
	for (x = 0; x < 256; x++)
		setrgb(x, 0, 0, 0);
	vga_outpw(0x3c4, 0x0f02);
	for (x = 0; x < 64000; x++)
		vga_write(x, hback[x]);

	memcpy(tmppal, pal, 768);
	memset(tmppal, 0, 32 * 3);
	memset(tmppal + 128 * 3, 0, 32 * 3);
	memset(fpal, 0, 768);

	for (y = 0; y <= 63 && !dis_exit(); y++) {
		vga_frame();
		setpal(256);
		for (x = 0; x < 768; x++)
			if (fpal[x] < tmppal[x])
				fpal[x]++;
	}

	memcpy(tmppal, pal, 768);
	memcpy(fpal, pal, 768);
	memset(fpal, 0, 32 * 3);
	memset(fpal + 128 * 3, 0, 32 * 3);
	setpal(256);

	for (x = 0; x <= 30; x++)
		memcpy(font + x * FONTW + 104, fbuf + x * 640, 133);
	scp = 133;

	while (dis_musplus() < 0 && !dis_exit())
		vga_poll();

	sss = 0;
	for (y = 0; y <= 63 * 2 && !dis_exit(); y++) {
		vga_frame();
		if (y & 1) {
			setpal(177);
			for (x = 0; x < 177 * 3; x++)
				if (fpal[x] < tmppal[x])
					fpal[x]++;
		}
		scr(sss);
		sss = sss == 2 ? 0 : sss + 1;
	}

	memset(tmppal, 0, 768);

	/* to the end: fade out from 11 rows before the next +++ */
	do {
		vga_frame();
		if (dis_musplus() == -11)
			fadeout = 1;
		if (fadeout) {
			if (fp == 64)
				quit = 1;
			else
				fp++;
			for (x = 0; x < 256; x++) {
				setrgb(x, fpal[x * 3 + 0], fpal[x * 3 + 1], fpal[x * 3 + 2]);
				if (fpal[x * 3 + 0] > tmppal[x * 3 + 0]) fpal[x * 3 + 0]--;
				if (fpal[x * 3 + 1] > tmppal[x * 3 + 1]) fpal[x * 3 + 1]--;
				if (fpal[x * 3 + 2] > tmppal[x * 3 + 2]) fpal[x * 3 + 2]--;
			}
		}
		scr(sss);
		sss = sss == 2 ? 0 : sss + 1;
	} while (!dis_exit() && !quit);
	vga_set_present(NULL);
	return 0;
}
