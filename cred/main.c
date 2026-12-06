/*
 * CRED, the credits: for each part a 160x100 picture slides in from the
 * right over the top half of the screen while its credits rise into the
 * bottom half under the split, hold, then both slide away.
 * CREDITS/MAIN.C with its TWEAK.ASM on the VGA of common/vga.c. Drawn
 * with OpenGL from the VGA's DAC, the split and the pan (present_gl,
 * gl.c), or with -v as the VGA shows it.
 *
 * The pictures are the .UH files INCBIN put in the exe, taken from the
 * released MAIN/DATA/CRED.EXE (unpacked): a 16 byte header, the palette,
 * then the pixels, 160 to a row. Seven of the source's PICS/PIC*.LBM are
 * older than what was released (PIC02 says PARTPIC MISSING). font.bin
 * is FONA.INC's first 32 rows of 1500 pixels, all MAIN.C reads.
 */

#include <stdio.h>
#include <string.h>
#include "dis.h"
#include "graphics.h"
#include "vga.h"
#include "cred.h"

#define FONAY 32
#define PICSIZE (16 + 768 + 160 * 100)

static unsigned char font[FONAY][1500];
static int fonap[256];
static int fonaw[256];

static const struct {
	const char *file;
	const char *text;	/* lines, each ended by \0, an empty one ends */
} screens[] = {
	{ "pic01.bin", "GRAPHICS - MARVEL\0" "MUSIC - SKAVEN\0" "CODE - WILDFIRE\0" },
	{ "pic02.bin", "GRAPHICS - MARVEL\0" "MUSIC - SKAVEN\0" "CODE - PSI\0" },
	{ "pic03.bin", "GRAPHICS - MARVEL\0" "MUSIC - SKAVEN\0" "CODE - WILDFIRE\0" "ANIMATION - TRUG\0" },
	{ "pic04.bin", "\0GRAPHICS - PIXEL\0" },
	{ "pic05.bin", "GRAPHICS - PIXEL\0" "MUSIC - PURPLE MOTION\0" "CODE - PSI\0" },
	{ "pic05b.bin", "\0MUSIC - PURPLE MOTION\0" "CODE - TRUG\0" },
	{ "pic06.bin", "\0MUSIC - PURPLE MOTION\0" "CODE - PSI\0" },
	{ "pic07.bin", "\0MUSIC - PURPLE MOTION\0" "CODE - PSI\0" },
	{ "pic08.bin", "\0GRAPHICS - PIXEL\0" "MUSIC - PURPLE MOTION\0" },
	{ "pic09.bin", "GRAPHICS - PIXEL\0" "MUSIC - PURPLE MOTION\0" "CODE - TRUG\0" "RENDERING - TRUG\0" },
	{ "pic10.bin", "GRAPHICS - PIXEL, SKAVEN\0" "MUSIC - PURPLE MOTION\0" "CODE - PSI\0" },
	{ "pic10b.bin", "GRAPHICS - PIXEL, SKAVEN\0" "MUSIC - PURPLE MOTION\0" "CODE - PSI\0" },
	{ "pic11.bin", "\0MUSIC - PURPLE MOTION\0" "CODE - WILDFIRE\0" },
	{ "pic12.bin", "\0MUSIC - PURPLE MOTION\0" "CODE - WILDFIRE\0" },
	{ "pic13.bin", "\0MUSIC - PURPLE MOTION\0" "CODE - PSI\0" },
	{ "pic14.bin", "GRAPHICS - PIXEL\0" "MUSIC - PURPLE MOTION\0" "CODE - TRUG\0" "RENDERING - TRUG\0" },
	{ "pic14b.bin", "\0MUSIC - PURPLE MOTION\0" "CODE - PSI\0" },
	{ "pic15.bin", "GRAPHICS - MARVEL\0" "MUSIC - PURPLE MOTION\0" "CODE - PSI\0" },
	{ "pic16.bin", "\0MUSIC - SKAVEN\0" "CODE - PSI\0" },
	{ "pic17.bin", "\0GRAPHICS - PIXEL\0" "MUSIC - PURPLE MOTION\0" },
	{ "pic18.bin", "GRAPHICS - PIXEL\0" "MUSIC - PURPLE MOTION\0" "CODE - WILDFIRE\0" },
};

#define NSCREENS (int)(sizeof screens / sizeof screens[0])

static unsigned char pics[NSCREENS][PICSIZE];

/* For OpenGL: the credits as drawn (320x200, all the font's rows), the
   picture, and the split (in scan lines) and pan as last set */
static int gl;
static unsigned char credits[200][320], picture[100][160];
static float split = 400, panned;

static void present_gl(void)
{
	cred_gl_draw(vga_dac, split, panned);
	swap_buffers();
}

/* TWEAK.ASM */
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
	vga_outpw(0x3d4, 0x5013);	/* 640 wide */
	vga_outpw(0x3d4, 0x0109);
	vga_outpw(0x3d4, 0x6418);	/* line compare */
	vga_outpw(0x3d4, 0x0f07);	/* 8th bit */
	vga_inp(0x3da);
	vga_outp(0x3c0, 0x30);		/* (pel panning off under the split) */
	vga_outp(0x3c0, 0x61);
}

static void tw_clrscr(void)
{
	unsigned a;

	vga_outpw(0x3c4, 0x0f02);
	for (a = 0; a < 0x4000; a++)
		vga_write(a, 0);
}

/* (80 bytes a line, half the screen's 160: a line of text is every
   other line of the font, the rest off to the right) */
static void tw_putpixel(int x, int y, int color)
{
	vga_outpw(0x3c4, 0x02 | 0x100 << (x & 3));
	vga_write((unsigned)(x / 4 + y * 80) & 0xffff, color);
	if (x >= 0 && x < 320 && y >= 0 && y < 200)
		credits[y][x] = color;
}

static void tw_setpalette(const unsigned char *pal)
{
	int a;

	vga_outp(0x3c8, 0);
	for (a = 0; a < 768; a++)
		vga_outp(0x3c9, pal[a]);
}

static void tw_setstart(int start)
{
	vga_outpw(0x3d4, 0x0d | (start & 0xff) << 8);
	vga_outpw(0x3d4, 0x0c | (start & 0xff00));
}

static void tw_setsplit(int start)
{
	vga_outpw(0x3d4, 0x18 | (start & 0xff) << 8);
	vga_outpw(0x3d4, 0x07 | (((start >> 8) << 4 & 0x10) | 0x0f) << 8);
}

/* MAIN.C */
static void prt(int x, int y, const char *txt)
{
	int x2w, x2, y2, y2w = y + FONAY, sx;

	while (*txt) {
		x2w = fonaw[(unsigned char)*txt] + x;
		sx = fonap[(unsigned char)*txt];
		for (x2 = x; x2 < x2w; x2++) {
			for (y2 = y; y2 < y2w; y2++)
				tw_putpixel(x2, y2, font[y2 - y][sx]);
			sx++;
		}
		x = x2 + 2;
		txt++;
	}
}

static const char *prtc(int x, int y, const char *txt)
{
	int w = 0;
	const char *t = txt;

	while (*t)
		w += fonaw[(unsigned char)*t++] + 2;
	prt(x - w / 2, y, txt);
	return t + 1;
}

static void pan(int yy)
{
	tw_setstart(160 * 200 + yy / 4);
	vga_outp(0x3c0, 0x33);
	vga_outp(0x3c0, (yy & 3) << 1);
}

static void screenin(const unsigned char *pic, const char *text)
{
	int a, x, y, v;

	tw_setsplit(400);
	tw_clrscr();
	tw_setstart(160 * 200);
	split = 400;
	panned = 0;
	vga_frame();
	memset(credits, 0, sizeof credits);
	tw_setpalette(pic + 16);
	pic += 784;

	y = 16;
	while (*(text = prtc(160, y, text)))
		y += FONAY + 10;

	for (x = 0; x < 160; x++)
		for (y = 0; y < 100; y++)
			tw_putpixel(400 + x, 400 + y * 2, pic[y * 160 + x] + 16);
	if (gl) {
		for (y = 0; y < 100; y++)
			for (x = 0; x < 160; x++)
				picture[y][x] = pic[y * 160 + x] + 16;
		cred_gl_screen(&picture[0][0], &credits[0][0]);
	}

	for (y = 200 * 128; y > 0 && !dis_exit(); y = y * 12 / 13) {
		vga_frame();
		tw_setsplit(y / 128 + 200);
		pan(320 - y / 80);
		split = y / 128.0f + 200;
		panned = 320 - y / 80.0f;
	}
	for (a = 0; a < 200 && !dis_exit(); a++)
		vga_frame();
	for (y = 0, v = 0; y < 128 * 200 && !dis_exit(); y = y + v, v += 15) {
		vga_frame();
		tw_setsplit(y / 128 + 200);
		pan(320 + y / 80);
		split = y / 128.0f + 200;
		panned = 320 + y / 80.0f;
	}
}

static void init(void)
{
	static const char order[] =
		"ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789/?!:,.\"()+-";
	const char *fonaorder = order;
	int x, y, a, b, p;

	for (x = 0; x < 1500 && *fonaorder;) {
		while (x < 1500) {
			for (y = 0; y < FONAY; y++)
				if (font[y][x])
					break;
			if (y != FONAY)
				break;
			x++;
		}
		b = x;
		while (x < 1500) {
			for (y = 0; y < FONAY; y++)
				if (font[y][x])
					break;
			if (y == FONAY)
				break;
			x++;
		}
		fonap[(unsigned char)*fonaorder] = b;
		fonaw[(unsigned char)*fonaorder] = x - b;
		fonaorder++;
	}
	fonap[32] = 1500 - 32;
	fonaw[32] = 8;

	/* the pictures' colors move up 16, under them the font's grays */
	for (p = 0; p < NSCREENS; p++) {
		memmove(&pics[p][16 * 3 + 16], &pics[p][16], 768 - 16 * 3);
		for (a = 0; a < 10; a++)
			pics[p][a * 3 + 0 + 16] = pics[p][a * 3 + 1 + 16] =
				pics[p][a * 3 + 2 + 16] = 7 * a;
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
		fprintf(stderr, "cred: can't read %s\n", name);
		return -1;
	}
	return 0;
}

int main(int argc, char **argv)
{
	int a;

	if (load("font.bin", font, sizeof font) < 0)
		return 1;
	for (a = 0; a < NSCREENS; a++)
		if (load(screens[a].file, pics[a], PICSIZE) < 0)
			return 1;
	if (init_graphics("Cred", argc, argv) < 0) {
		fprintf(stderr, "Can't init graphics\n");
		return 1;
	}

	dis_partstart();
	/* in the demo, after the end picture's fade at the +++ at order 27 */
	dis_music(0, 26, 56);

	init();
	tw_opengraph();
	tw_setstart(160 * 200);
	gl = !vga_look();
	if (gl) {
		cred_gl_init();
		vga_set_present(present_gl);
	}
	for (a = 0; a < NSCREENS && !dis_exit(); a++)
		screenin(pics[a], screens[a].text);
	vga_set_present(NULL);
	return 0;
}
