/*
 * ENDSCRL, the end scroller: endscrol.txt rolls up a 640x400 16 color
 * screen in gray, a scan line every other retrace, while the end music
 * loops (order 63 jumps back to 33), until the line starting with %.
 * ENDSCRL/MAIN.C with its ASMYT.ASM on the VGA of common/vga.c. Drawn
 * with OpenGL from the VGA's DAC and the scan lines (present_gl, gl.c),
 * or with -v as the VGA shows it.
 *
 * As released (MAIN/DATA/ENDSCRL.EXE, unpacked), which is newer than the
 * source: the font (font.bin, from the exe) is 1550 pixels wide with 25
 * lines a row of text and more characters, a text line "[NN" is NN blank
 * scan lines, and "%" ends the part. endscrol.txt is MAIN/DATA's.
 */

#include <stdio.h>
#include <string.h>
#include "dis.h"
#include "graphics.h"
#include "vga.h"
#include "endscrl.h"

#define FONAY	25
#define FONAW	1550

static unsigned char font[30][FONAW];
static const char fonaorder[] =
	"ABCDEFGHIJKLMNOPQRSTUVWXabcdefghijklmnopqrstuvwxyz0123456789!?,.:"
	"\x8f\x8f()+-*='Z\x84\x94Y/&";
static int fonap[256];
static int fonaw[256];

static unsigned char text[64000];
static const unsigned char *tptr = text;
static int tstart, chars;
static const int mtau[8] = { 128, 64, 32, 16, 8, 4, 2, 1 };

static unsigned char textline[100];
static unsigned char scanbuf[4][80];

/* For OpenGL: the scan lines made, and the screen's bottom as shown */
static int gl, lines;
static float place;

static void present_gl(void)
{
	endscrl_gl_draw(vga_dac, place);
	swap_buffers();
}

/* the scan line in scanbuf as colors, to gl.c */
static void gl_line(void)
{
	unsigned char line[640];
	int x, p;

	for (x = 0; x < 640; x++) {
		line[x] = 0;
		for (p = 0; p < 4; p++)
			if (scanbuf[p][x / 8] & mtau[x & 7])
				line[x] |= 1 << p;
	}
	endscrl_gl_line(lines, line);
}

/* ASMYT.ASM */
static void setstart(int start)
{
	vga_outpw(0x3d4, 0x0d | (start & 0xff) << 8);
	vga_outpw(0x3d4, 0x0c | (start & 0xff00));
}

static void setrgbpalette(int p, int r, int g, int b)
{
	vga_outp(0x3c8, p);
	vga_outp(0x3c9, r);
	vga_outp(0x3c9, g);
	vga_outp(0x3c9, b);
}

static void copyline(unsigned dest, const unsigned char *src)
{
	int x;

	for (x = 0; x < 80; x++)
		vga_write(dest + x, src[x]);
}

/* MAIN.C: the next scan line; 1 at the % line */
static int do_scroll(void)
{
	static int yscrl = 0;
	static int line = 0;
	int a, b, x, m, p;

	if (line == 0) {
		for (a = 0, tstart = 0, chars = 0; *tptr != '\n'; a++, chars++) {
			textline[a] = *tptr;
			tstart += fonaw[*tptr++] + 2;
		}
		textline[a] = *tptr++;
		tstart = (639 - tstart) / 2;
		if (textline[0] == '[')
			chars = 0;
	}
	memset(scanbuf, 0, sizeof scanbuf);

	for (a = 0, x = tstart; a < chars; a++, x += 2)
		for (b = 0; b < fonaw[textline[a]]; b++, x++) {
			int v = font[line][fonap[textline[a]] + b];

			m = mtau[x & 7];
			for (p = 0; p < 4; p++)
				if (v & 1 << p)
					scanbuf[p][x / 8] ^= m;
		}
	for (p = 0; p < 4; p++) {
		vga_outpw(0x3c4, 0x02 | 0x100 << p);
		copyline(80 * yscrl, scanbuf[p]);
		copyline(80 * (yscrl + 401), scanbuf[p]);
	}
	if (gl)
		gl_line();
	lines++;
	yscrl = (yscrl + 1) % 401;
	if (textline[0] != '[')
		line = (line + 1) % FONAY;
	else
		line = (line + 1) %
			((textline[1] - '0') * 10 + textline[2] - '0');
	setstart(yscrl * 80 + 80 * 1);
	return textline[0] == '%';	/* (exit(0)) */
}

static void init(void)
{
	const unsigned char *o = (const unsigned char *)fonaorder;
	int x, y, b;

	for (x = 0; x < FONAW && *o;) {
		while (x < FONAW) {
			for (y = 0; y < FONAY; y++)
				if (font[y][x])
					break;
			if (y != FONAY)
				break;
			x++;
		}
		b = x;
		while (x < FONAW) {
			for (y = 0; y < FONAY; y++)
				if (font[y][x])
					break;
			if (y == FONAY)
				break;
			x++;
		}
		fonap[*o] = b;
		fonaw[*o] = x - b;
		o++;
	}
	fonap[32] = FONAW - 20;
	fonaw[32] = 16;
}

int main(int argc, char **argv)
{
	FILE *f;
	int a;

	f = fopen("font.bin", "rb");
	if (!f || fread(font, 1, sizeof font, f) != sizeof font) {
		fprintf(stderr, "endscrl: can't read font.bin\n");
		return 1;
	}
	fclose(f);
	f = fopen("endscrol.txt", "rb");
	if (!f) {
		fprintf(stderr, "endscrl: can't read endscrol.txt\n");
		return 1;
	}
	fread(text, 1, 60000, f);
	fclose(f);
	if (init_graphics("Endscrl", argc, argv) < 0) {
		fprintf(stderr, "Can't init graphics\n");
		return 1;
	}

	dis_partstart();
	/* in the demo, after the credits */
	dis_music(0, 43, 63);
	vga_frame();
	vga_setmode(0x0e);		/* 640x200 16 colors */
	vga_outpw(0x3d4, 0x0009);	/* 400 lines */
	setrgbpalette(1, 20, 20, 20);
	setrgbpalette(2, 40, 40, 40);
	for (a = 3; a < 16; a++)
		setrgbpalette(a, 60, 60, 60);

	init();
	gl = !vga_look();
	if (gl) {
		endscrl_gl_init();
		vga_set_present(present_gl);
	}
	/* fast, the long scroll at 16 times the rest's speed */
	vga_fast_skip(16);

	/* (for OpenGL a scan line behind, so the newest comes in whole) */
	while (!dis_exit()) {
		place = lines - 1;
		if (vga_frame() == 1) {
			place = lines - 0.5f;
			vga_frame();
		}
		if (do_scroll())
			break;
	}
	vga_set_present(NULL);
	vga_fast_skip(1);
	return 0;
}
