/*
 * PANICEND, the screen switching off like a TV: the troll TECHNO left on
 * the screen squashes to a line, the line shrinks to a dot and the dot
 * fades. PANIC/SHUTDOWN.C with its TWEAK.ASM and ASMYT.ASM on the VGA of
 * common/vga.c. Outside the demo it shows MONSTER.U first, as SHUTDOWN.C
 * did when not built for the loader.
 *
 * Drawn with OpenGL: the squash (gl.c) at the window's resolution from the
 * whole picture upscaled with xBR, the rest of the VGA's screen upscaled with xBR
 * (xbr_vga_present); with -v as the VGA shows it.
 */

#include <stdio.h>
#include <string.h>
#include <math.h>
#include "dis.h"
#include "graphics.h"
#include "vga.h"
#include "xbr.h"
#include "panic.h"

static unsigned char kuva[64000];
static unsigned char kuvapal[768];
static unsigned char fadepals[64][768];

/* For OpenGL: the picture (the right half of the 640x400 screen) as the
   squash starts, and the band of it the VGA shows (the loop's a) */
static int gl;
static unsigned char trollpic[320 * 400];
static int band;

/* rows 100 - a / 2 on, a of them, each on two scan lines */
static void present_band(void)
{
	panic_gl_band(vga_dac, 200 - band / 2 * 2, band * 2);
	swap_buffers();
}

/* TWEAK.ASM: 640x400, 160 bytes a line */
static void tw_opengraph(void)
{
	unsigned a;

	vga_setmode(0x13);
	vga_outpw(0x3c4, 0x0604);	/* chain4 off */
	vga_outpw(0x3c4, 0x0f02);
	for (a = 0; a < 0x10000; a++)	/* clear vmem */
		vga_write(a, 0);
	vga_outpw(0x3d4, 0x0014);	/* crtc long off */
	vga_outpw(0x3d4, 0xe317);	/* crtc byte on */
	vga_outpw(0x3d4, 0x0009);	/* 400 */
	vga_outpw(0x3d4, 0x5013);	/* 640 wide */
}

static void tw_putpixel(int x, int y, int color)
{
	vga_outpw(0x3c4, 0x02 | 0x100 << (x & 3));
	vga_write((x >> 2) + y * 160, color);
}

static int tw_getpixel(int x, int y)
{
	vga_outpw(0x3ce, 0x04 | (x & 3) << 8);
	return vga_read(y * 160 + (x >> 2));
}

static void tw_setpalette(const unsigned char *pal)
{
	int a;

	vga_outp(0x3c8, 0);
	for (a = 0; a < 768; a++)
		vga_outp(0x3c9, pal[a]);
}

static void tw_setrgbpalette(int c, int r, int g, int b)
{
	vga_outp(0x3c8, c);
	vga_outp(0x3c9, r);
	vga_outp(0x3c9, g);
	vga_outp(0x3c9, b);
}

static void tw_setstart(int start)
{
	vga_outpw(0x3d4, 0x0d | (start & 0xff) << 8);
	vga_outpw(0x3d4, 0x0c | (start & 0xff00));
}

/* ASMYT.ASM: count words, through the latches in write mode 1 */
static void copyline(unsigned from, unsigned to, int count)
{
	int a;

	for (a = 0; a < count * 2; a++) {
		vga_read(from + a);
		vga_write(to + a, 0);
	}
}

static void getpal(unsigned char *pal)
{
	int a;

	vga_outp(0x3c7, 0);
	for (a = 0; a < 768; a++)
		pal[a] = vga_inp(0x3c9);
}

static void shutdown(void)
{
	int x, y, a, b;

	if (gl) {
		for (y = 0; y < 400; y++)
			for (x = 0; x < 320; x++)
				trollpic[y * 320 + x] = tw_getpixel(x + 320, y);
		panic_gl_init(trollpic, kuvapal);
		xbr_vga_present(kuvapal);
	}
	for (a = 0; a < 320; a++)
		tw_putpixel(a, 0, 0);
	for (a = 0; a < 64; a++)
		for (b = 3; b < 768; b++)
			fadepals[a][b] = (a * 63 + kuvapal[b] * (64 - a)) / 64;
	for (y = 0; y < 100; y++)
		for (x = 0; x < 320; x++)
			tw_putpixel(x, y + 150, tw_getpixel(x + 320, y * 4));
	tw_setstart(100 * 160);
	vga_frame();
	vga_outpw(0x3d4, 0x4109);
	vga_outpw(0x3ce, 0x4105);	/* latch transfer mode */
	vga_outpw(0x3c4, 0x0f02);	/* map mask 1111 */
	tw_setpalette(fadepals[3]);
	tw_setrgbpalette(0, 63, 63, 63);
	tw_setstart(0);
	vga_frame();
	tw_setpalette(fadepals[20]);
	vga_outpw(0x3d4, 0xa013);
	vga_frame();
	for (a = 32; a > 2 && !dis_exit(); a = a * 5 / 6) {
		vga_frame();
		tw_setpalette(fadepals[63 - a]);
		for (b = a / 2; b <= a; b++) {
			copyline(0, 200 * 160 - b * 320, 80);
			copyline(0, 200 * 160 + b * 320, 80);
		}
		for (b = 0; b < a; b++)
			copyline(80 + (400 * b / a) * 160,
						200 * 160 + (b - a / 2) * 320, 80);
		if (gl) {		/* shown from the next retrace */
			band = a;
			vga_set_present(present_band);
		}
	}
	if (gl)				/* the line */
		xbr_vga_present(kuvapal);

	copyline(0, 202 * 160, 80);
	copyline(0, 198 * 160, 80);
	vga_outpw(0x3ce, 0x4005);
	vga_outpw(0x3c4, 0x0f02);

	for (x = 20; x <= 160 && !dis_exit(); x += 3) {
		vga_frame();
		tw_putpixel(x, 200, 0);
		tw_putpixel(320 - x, 200, 0);
		tw_putpixel(x + 1, 200, 0);
		tw_putpixel(319 - x, 200, 0);
		tw_putpixel(x + 2, 200, 0);
		tw_putpixel(318 - x, 200, 0);
		tw_putpixel(x + 3, 200, 0);
		tw_putpixel(317 - x, 200, 0);
	}

	tw_putpixel(160, 200, 1);
	for (a = 0; a < 60 && !dis_exit(); a++) {
		vga_frame();
		b = cos(a / 120.0 * 3 * 2 * 3.1415926535) * 31.0 + 32;
		tw_setrgbpalette(1, b, b, b);
	}
	for (a = 0; a < 70 && !dis_exit(); a++)	/* sleep(1) */
		vga_frame();
	xbr_vga_present(NULL);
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
		fprintf(stderr, "panic: can't read %s\n", name);
		return -1;
	}
	return 0;
}

int main(int argc, char **argv)
{
	int x, y;

	if (init_graphics("Panic", argc, argv) < 0) {
		fprintf(stderr, "Can't init graphics\n");
		return 1;
	}

	dis_partstart();
	/* in the demo, after TECHNO's troll */
	dis_music(1, 37, 50);

	if (!dis_indemo()) {
		if (load("monster.bin", kuva, sizeof kuva) < 0 ||
		    load("monsterpal.bin", kuvapal, sizeof kuvapal) < 0)
			return 1;
		tw_opengraph();
		tw_setstart(80);
		for (y = 0; y < 200; y++)
			for (x = 0; x < 320; x++) {
				tw_putpixel(x + 320, y * 2, kuva[y * 320 + x]);
				tw_putpixel(x + 320, y * 2 + 1, kuva[y * 320 + x]);
			}
		tw_setpalette(kuvapal);
	} else
		getpal(kuvapal);
	gl = !vga_look();
	shutdown();
	return 0;
}
