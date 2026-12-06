/*
 * ALKU, the opening titles: "A Future Crew Production", "First Presented
 * at Assembly 93", "in" and the logo, then the landscape scrolls by with
 * the credits. ALKU/MAIN.C on the VGA of common/vga.c; the text fades in
 * and out by palette, the credits scroll by XORing their changes into the
 * planes, and the landscape pans with the CRT start and pel panning.
 * Drawn with OpenGL from the VGA's state (present_gl, gl.c), or with -v
 * as the VGA shows it.
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "dis.h"
#include "graphics.h"
#include "vga.h"
#include "alku.h"

#define SCRLF 9

static unsigned char hzpic[128784];	/* HOI.U: header, palette, 640x200 */
static unsigned char font[32][1500];	/* FONA: 2 bit pixels, 30 rows */

static unsigned char palette[768];	// pic
static unsigned char palette2[768];	// pic & text

static unsigned char fade1[768];	// black
static unsigned char fade2[768];	// text

static int picin[768];
static int textin[768];
static int textout[768];

/* the glyphs in font order; 0x8f and 0x99 are the logo's halves */
static const unsigned char *fonaorder = (const unsigned char *)
	"ABCDEFGHIJKLMNOPQRSTUVWXabcdefghijklmnopqrstuvwxyz0123456789!?,.:"
	"\x8f\x8f()+-*='\x8f\x99";
static int fonap[256];
static int fonaw[256];

/* (offset, value) changes to the text, a -1 pair after each plane */
static int dtau[4 * 80 * 183 * 2 + 8];
static unsigned char tbuf[186][352];
/* tbuf as the original reads it, x-2 reaching into the row before */
#define TBUF(y, x) (tbuf[0][(y) * 352 + (x)])

static int a = 0, p = 0, tptr = 0;

/* the landscape is moving a pixel each SCRLF retraces (present_gl draws
   it in between) */
static int scrolling;

static void init(void);
static void waitframes(int t);
static void fonapois(void);
static void prtc(int x, int y, const char *txt);
static void dofade(const unsigned char *pal1, const unsigned char *pal2);
static void addtext(int tx, int ty, const char *txt);
static int do_scroll(int mode);
static void faddtext(int tx, int ty, const char *txt);
static void fmaketext(int scrl);
static void ffonapois(void);
static void present_gl(void);

static int load(const char *name, void *buf, size_t size)
{
	FILE *f = fopen(name, "rb");
	size_t n = 0;

	if (f) {
		n = fread(buf, 1, size, f);
		fclose(f);
	}
	if (n != size) {
		fprintf(stderr, "alku: can't read %s\n", name);
		return -1;
	}
	return 0;
}

int main(int argc, char **argv)
{
	int aa, f;

	if (load("hzpic.bin", hzpic, sizeof hzpic) < 0 ||
	    load("font.bin", font, 30 * 1500) < 0)
		return 1;
	if (init_graphics("Alku", argc, argv) < 0) {
		fprintf(stderr, "Can't init graphics\n");
		return 1;
	}

	vga_setmode(0x03);

	init();
	if (!vga_look()) {
		alku_gl_init(hzpic + 784, hzpic + 16);
		vga_set_present(present_gl);
	}

	while (dis_sync() < 1 && !dis_exit())
		vga_poll();

	prtc(160, 120, "A");
	prtc(160, 160, "Future Crew");
	prtc(160, 200, "Production");
	dofade(fade1, fade2); waitframes(300); dofade(fade2, fade1); fonapois();

	while (dis_sync() < 2 && !dis_exit())
		vga_poll();

	prtc(160, 160, "First Presented");
	prtc(160, 200, "at Assembly 93");
	dofade(fade1, fade2); waitframes(300); dofade(fade2, fade1); fonapois();

	while (dis_sync() < 3 && !dis_exit())
		vga_poll();

	prtc(160, 120, "in");
	prtc(160, 160, "\x8f");
	prtc(160, 179, "\x99");
	dofade(fade1, fade2); waitframes(300); dofade(fade2, fade1); fonapois();

	while (dis_sync() < 4 && !dis_exit())
		vga_poll();

	memcpy(fadepal, fade1, 768);
	cop_fadepal = picin;
	cop_dofade = 128;
	scrolling = 1;
	for (a = 1, p = 1, f = 0, frame_count = 0; cop_dofade != 0 && !dis_exit();)
		do_scroll(2);

	for (f = 60; a < 320 && !dis_exit();) {
		if (f == 0) {
			cop_fadepal = textin;
			cop_dofade = 64;
			f += 20;
		} else if (f == 50) {
			cop_fadepal = textout;
			cop_dofade = 64;
			f++;
		} else if (f > 50 && cop_dofade == 0) {
			cop_pal = palette; do_pal = 1; f++;
			memset(tbuf, 0, 186 * 320);
			switch (tptr++) {
			case 0:
				addtext(160, 50, "Graphics");
				addtext(160, 90, "Marvel");
				addtext(160, 130, "Pixel");	// sucks
				ffonapois();
				break;
			case 1:
				faddtext(160, 50, "Music");
				faddtext(160, 90, "Purple Motion");
				faddtext(160, 130, "Skaven");
				ffonapois();
				break;
			case 2:
				faddtext(160, 30, "Code");
				faddtext(160, 70, "Psi");
				faddtext(160, 110, "Trug");
				faddtext(160, 148, "Wildfire");
				ffonapois();
				break;
			case 3:
				faddtext(160, 50, "Additional Design");
				faddtext(160, 90, "Abyss");
//				faddtext(160,110,"Useless Design");
				faddtext(160, 130, "Gore");
				ffonapois();
				break;
			case 4:
				ffonapois();
				break;
			default:
				faddtext(160, 80, "BUG BUG BUG");
				faddtext(160, 130, "Timing error");
				ffonapois();
				break;
			}
			while (((a & 1) || dis_sync() < 4 + tptr) && !dis_exit() && a < 319)
				do_scroll(0);
			aa = a;
			if (aa < 320 - 12)
				fmaketext(aa + 16);
			f = 0;
		} else
			f++;
		do_scroll(1);
	}
	scrolling = 0;
	if (f > 63 / SCRLF)
		dofade(palette2, palette);
	fonapois();
	close_copper();
	vga_set_present(NULL);
	return 0;
}

/* The screen as the VGA shows it, drawn with OpenGL: the text's levels
   (bits 6 and 7) from the screen, scan lines from the CRT start (176
   bytes each, to the line compare at 368; below, the split shows the
   empty top of memory), and the landscape from its picture, from the
   start and pel panning's pixel and between there and the next */
static void present_gl(void)
{
	static unsigned char text[400][320];
	int start = cop_start, pan = cop_scrl >> 1, x, s;
	float scroll;

	for (s = 0; s < 400; s++)
		for (x = 0; x < 320; x++) {
			int px = x + pan;

			text[s][x] = s > 368 ? 0 : (vga_mem[px & 3][(start +
				s * 176 + (px >> 2)) & 0xffff] >> 6) * 85;
		}
	scroll = (start % 88) * 4 + pan;
	if (scrolling)
		scroll += (frame_count < SCRLF ? frame_count : SCRLF) /
							(float)SCRLF;
	alku_gl_draw(&text[0][0], vga_dac, scroll);
	swap_buffers();
}

static void init(void)
{
	int a, b, x, y;

	dis_partstart();
	/* the demo's first part: from the start of Skaven's tune */
	dis_music(0, 0, 0);
	tw_opengraph();
	init_copper();
	tw_setpalette(fade1);
	memcpy(palette, hzpic + 16, 768);

	for (a = 0; a < 88; a++) {
		outline(hzpic + a * 4 + 784, a + 176 * 50);
		outline(hzpic + a * 4 + 784, a + 176 * 50 + 88);
	}

	for (y = 0; y < 32; y++) {
		for (a = 0; a < 1500; a++) {
			switch (font[y][a] & 3) {
			case 0x1: b = 0x40; break;
			case 0x2: b = 0x80; break;
			case 0x3: b = 0xc0; break;
			default: b = 0;
			}
			font[y][a] = b;
		}
	}

	for (y = 0; y < 768; y += 3) {
		int c = y < 64 * 3 ? 0 : y < 128 * 3 ? 1 : y < 192 * 3 ? 2 : 3;

		if (c == 0) {
			palette2[y + 0] = palette[y + 0];
			palette2[y + 1] = palette[y + 1];
			palette2[y + 2] = palette[y + 2];
		} else {
			for (b = 0; b < 3; b++)
				palette2[y + b] = ((fade2[y + b] = palette[c * 3 + b]) * 63 +
					palette[y % (64 * 3) + b] * (63 - palette[c * 3 + b])) >> 6;
		}
	}

	for (a = 192; a < 768; a++)
		palette[a] = palette[a - 192];

	for (x = 0; x < 1500 && *fonaorder;) {
		while (x < 1500) {
			for (y = 0; y < 32; y++)
				if (font[y][x])
					break;
			if (y != 32)
				break;
			x++;
		}
		b = x;
		while (x < 1500) {
			for (y = 0; y < 32; y++)
				if (font[y][x])
					break;
			if (y == 32)
				break;
			x++;
		}
		fonap[*fonaorder] = b;
		fonaw[*fonaorder] = x - b;
		fonaorder++;
	}
	fonap[32] = 1500 - 20;
	fonaw[32] = 16;

	for (a = 0; a < 768; a++) {
		textin[a] = (palette2[a] - palette[a]) * 256 / 64;
		textout[a] = (palette[a] - palette2[a]) * 256 / 64;
		picin[a] = (palette[a] - fade1[a]) * 256 / 128;
	}
}

static void waitframes(int t)
{
	while (frame_count < t && !dis_exit())
		vga_frame();
	frame_count = 0;
}

/* Clear the text bits (6 and 7) from the screen */
static void fonapois(void)
{
	unsigned a;
	int pl;

	for (pl = 0; pl < 4; pl++) {
		vga_outpw(0x3c4, 0x02 | (1 << pl) << 8);
		vga_outpw(0x3ce, 0x04 | pl << 8);
		for (a = 160 * 64; a < 160U * (64 + 256); a++)
			vga_write(a, vga_read(a) & 63);
	}
}

static void prt(int x, int y, const char *txt)
{
	int x2w, x2, y2, y2w = y + 32, sx, d;

	while (*txt) {
		unsigned char ch = *txt;

		x2w = fonaw[ch] + x;
		sx = fonap[ch];
		for (x2 = x; x2 < x2w; x2++) {
			for (y2 = y; y2 < y2w; y2++) {
				d = font[y2 - y][sx];
				tw_putpixel(x2, y2, tw_getpixel(x2, y2) | d);
			}
			sx++;
		}
		x = x2 + 2;
		txt++;
	}
}

static void prtc(int x, int y, const char *txt)
{
	int w = 0;
	const char *t = txt;

	while (*t)
		w += fonaw[(unsigned char)*t++] + 2;
	prt(x - w / 2, y, txt);
}

static void dofade(const unsigned char *pal1, const unsigned char *pal2)
{
	static unsigned char pal[768];
	int a, b;

	for (a = 0; a < 64 && !dis_exit(); a++) {
		for (b = 0; b < 768; b++)
			pal[b] = (pal1[b] * (64 - a) + pal2[b] * a) >> 6;
		cop_pal = pal; do_pal = 1;
		while (frame_count < 1)
			vga_frame();
		frame_count = 0;
	}
}

static void addtext(int tx, int ty, const char *txt)
{
	int x, y, w = 0;
	const unsigned char *t = (const unsigned char *)txt;

	while (*t)
		w += fonaw[*t++] + 2;

	t = (const unsigned char *)txt; w /= 2;
	while (*t) {
		for (x = 0; x < fonaw[*t]; x++)
			for (y = 0; y < 32; y++)
				tbuf[y + ty][tx + x - w] = font[y][fonap[*t] + x];

		tx += fonaw[*t++] + 2;
	}
}

/* One pixel of scroll each SCRLF retraces; mode 0 only if it's time
   (the original's retrace interrupt counted frame_count meanwhile: here
   vga_poll runs the retraces due), 1 also moves the text */
static int do_scroll(int mode)
{
	vga_poll();
	if (mode == 0 && frame_count < SCRLF)
		return 0;
	while (frame_count < SCRLF)
		vga_frame();
	frame_count -= SCRLF;
	if (mode == 1)
		ascrolltext(a + p * 352, dtau);
	cop_start = a / 4 + p * 88; cop_scrl = (a & 3) * 2;

	if ((a & 3) == 0) {
		outline(hzpic + (a / 4 + 86) * 4 + 784, (a / 4 + 86) + 176 * 50);
		outline(hzpic + (a / 4 + 86) * 4 + 784, (a / 4 + 86) + 176 * 50 + 88);
	}
	a += 1; p ^= 1;
	return 1;
}

static void faddtext(int tx, int ty, const char *txt)
{
	int x, y, w = 0;
	const unsigned char *t = (const unsigned char *)txt;

	while (*t)
		w += fonaw[*t++] + 2;

	t = (const unsigned char *)txt; w /= 2;
	while (*t) {
		for (x = 0; x < fonaw[*t]; x++)
			for (y = 0; y < 32; y++)
				tbuf[y + ty][tx + x - w] = font[y][fonap[*t] + x];

		do_scroll(0);
		tx += fonaw[*t++] + 2;
	}
}

/* Put the text on the screen at scrl and list its changes for
   ascrolltext, scrolling meanwhile */
static void fmaketext(int scrl)
{
	int *p1 = dtau;
	int x, y, m;

	for (m = 0; m < 4; m++) {
		for (x = m; x < 320; x += 4) {
			for (y = 1; y < 184; y++)
				if (TBUF(y, x) != TBUF(y, x - 2)) {
					*p1++ = x / 4 + y * 176 + 100 * 176;
					*p1++ = TBUF(y, x) ^ TBUF(y, x - 2);
				}
			do_scroll(0);
		}
		*p1++ = -1;
		*p1++ = -1;
	}

	for (x = 0; x < 320; x++) {
		int pl = (x + scrl) & 3;

		vga_outpw(0x3c4, 0x02 | (1 << pl) << 8);
		vga_outpw(0x3ce, 0x04 | pl << 8);
		for (y = 1; y < 184; y++) {
			unsigned o = y * 176 + 176 * 100 + (x + scrl) / 4;

			vga_write(o, vga_read(o) ^ TBUF(y, x - 1 - 1));
			vga_write(o + 88, vga_read(o + 88) ^ TBUF(y, x - 1));
		}
		do_scroll(0);
	}

	while (a <= scrl)
		if (!do_scroll(0))
			vga_frame();
}

static void ffonapois(void)
{
	unsigned a;
	int pl;

	for (pl = 0; pl < 4; pl++) {
		vga_outpw(0x3c4, 0x02 | (1 << pl) << 8);
		vga_outpw(0x3ce, 0x04 | pl << 8);
		for (a = 160 * 64; a < 160U * (64 + 256 + 10); a++)
			vga_write(a, vga_read(a) & 0x3f);
		do_scroll(0);
	}
}
