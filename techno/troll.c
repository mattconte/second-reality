/*
 * The end of TECHNO (TECHNO/KOE.C after doit3, with KOEA.ASM's inittwk,
 * lineblit and setpalarea) on the VGA of common/vga.c: the troll picture
 * (TROLL.UP) goes into the right half of a 640x400 screen, slides in at
 * order 35, row 48, shakes as it lands with the colors flashing, and stays
 * up until the music's next +++. PANICEND takes the screen from there.
 *
 * The picture is drawn with OpenGL (troll_gl), upscaled with xBR, sliding
 * smoothly at the display's rate; with -v the VGA shows it (troll_vga), as the original.
 * Either way it goes into the VGA as the original put it, with the DAC,
 * for PANICEND to take.
 */

#include <stdio.h>
#include <string.h>
#include <SDL.h>
#include "dis.h"
#include "graphics.h"
#include "vga.h"
#include "opengl.h"
#include "koe.h"
#include "sin1024.h"


static unsigned char tpic[70718];	/* TROLL.UP */
static unsigned char tpalette[768];
static unsigned char tpalfade[16 * 768];
static unsigned char trowbuf[320];

static int word(const unsigned char *p)
{
	return (short)(p[0] | p[1] << 8);
}

/* READP.C */
static void treadp(unsigned char *dest, int row, const unsigned char *src)
{
	const unsigned char *end;
	int a;

	if (row == -1) {
		memcpy(dest, src + 16, word(src + 6) * 3);
		return;
	}
	if (row >= word(src + 4))
		return;
	src += word(src + 8) * 16;
	while (row--)
		src += word(src) + 2;
	end = src + 2 + word(src);
	for (src += 2; src < end; src++) {
		if (*src & 0x80) {
			for (a = *src++ & 0x7f; a > 0; a--)
				*dest++ = *src;
		} else
			*dest++ = *src;
	}
}

/* KOEA.ASM */
static void inittwk(void)
{
	unsigned a;

	vga_outp(0x3c8, 0);		/* clear palette */
	for (a = 0; a < 768; a++)
		vga_outp(0x3c9, 0);
	vga_outpw(0x3d4, 0x0009);	/* 400 rows */
	vga_outpw(0x3d4, 0x0014);	/* tweak */
	vga_outpw(0x3d4, 0xe317);
	vga_outpw(0x3c4, 0x0604);
	vga_outpw(0x3c4, 0x0f02);
	for (a = 0; a < 0x10000; a++)
		vga_write(a, 0);
}

static void lineblit(unsigned dest, const unsigned char *row)
{
	int pl, x;

	for (pl = 0; pl < 4; pl++) {
		vga_outpw(0x3c4, 0x02 | 0x100 << pl);
		for (x = 0; x < 80; x++)
			vga_write(dest + x, row[x * 4 + pl]);
	}
}

/* (count * 2 bytes from start, as the original: 171 colors for 256) */
static void tsetpalarea(const unsigned char *p, int start, int count)
{
	int a;

	vga_outp(0x3c8, start);
	for (a = 0; a < count * 2 + start; a++)
		vga_outp(0x3c9, p[a]);
}

/* the pel panning for xpos, with the start (xpos / 4) before the
   retrace: vga_frame shows the VGA as it is then (the original's went in
   just after it, for the frame it began) */
static void setpan(int xpos)
{
	vga_inp(0x3da);
	vga_outp(0x3c0, 0x13);
	vga_outp(0x3c0, (xpos & 3) * 2);
	vga_outp(0x3c0, 0x20);
}

/* The 640 wide screen, and TROLL.UP */
static int load(void)
{
	FILE *f;

	vga_setmode(0x13);
	inittwk();
	vga_outpw(0x3d4, 0x13 | 80 << 8);	/* 640 wide */

	f = fopen("troll.bin", "rb");
	if (!f || fread(tpic, 1, sizeof tpic, f) != sizeof tpic) {
		fprintf(stderr, "koe: can't read troll.bin\n");
		if (f)
			fclose(f);
		return -1;
	}
	fclose(f);
	return 0;
}

/* The picture into the right half of the screen (and into pix, 320x400,
   if it's given), and its palettes flashing brighter */
static void unpack(unsigned char *pix)
{
	unsigned char *p;
	int a, c, x, y;

	treadp(tpalette, -1, tpic);
	for (y = 0; y < 400; y++) {
		treadp(trowbuf, y, tpic);
		lineblit(80 + y * 160, trowbuf);
		if (pix)
			memcpy(pix + y * 320, trowbuf, 320);
	}

	p = tpalfade;
	for (y = 0; y < 16; y++) {
		x = 45 - y * 3;
		for (a = 0; a < 768; a++) {
			c = tpalette[a] + x;
			if (c > 63)
				c = 63;
			*p++ = c;
		}
	}
}

static void troll_vga(void)
{
	int a, b, c, count, xpos, xposa, ripple, ripplep;

	if (load() < 0)
		return;
	vga_frame();
	vga_frame();
	vga_frame();
	unpack(NULL);

	vga_frame();
	tsetpalarea(tpalette, 0, 256);

	/* (int 0fch 6: the music's order and row) */
	while (!dis_exit()) {
		if (!dis_muspos(&a, &b) || a > 35 || (a == 35 && b > 48))
			break;
		vga_poll();
	}
	count = 300;
	xposa = 0;
	xpos = 0;
	while (!dis_exit() && count > 0) {
		if (xpos == 320)
			break;
		xpos += xposa / 4;
		if (xpos > 320)
			xpos = 320;
		else
			xposa++;
		vga_outpw(0x3d4, 0x0d | (xpos / 4) << 8);
		setpan(xpos);
		count -= vga_frame();
	}
	count = 50;
	c = 0;
	ripple = 0;
	ripplep = 8;
	while (!dis_exit() && count > 0) {
		if (ripplep > 1023)
			ripplep = 1024;
		else
			ripplep = ripplep * 5 / 4;
		xpos = 320 + sin1024[ripple & 1023] / ripplep;
		ripple += ripplep + 100;
		vga_outpw(0x3d4, 0x0d | (xpos / 4) << 8);
		setpan(xpos);
		count -= vga_frame();
		if (c < 16) {
			tsetpalarea(tpalfade + c * 768, 0, 256);
			c++;
		}
	}
	tsetpalarea(tpalette, 0, 256);
	count = 420;
	xpos = 320;
	while (!dis_exit() && count > 0) {
		a = dis_musplus();
		if (a > -6 && a < 16)
			break;
		vga_outpw(0x3d4, 0x0d | (xpos / 4) << 8);
		setpan(xpos);
		count -= vga_frame();
	}
}

/*
 * troll_vga's loops a 70 Hz frame at a time (the frames on a clock), the
 * screen drawn as often as the display shows it: waiting for order 35, row
 * 48 (phase 0), sliding in (1, drawn between the frames), shaking as the
 * colors flash (2) and staying up until the music's next +++ (3).
 */
static void troll_gl(void)
{
	static unsigned char pix[320 * 400];
	Uint64 start, freq = demo_clock_freq();
	long done = 0;
	double t;
	int phase = 0, a, b, c = 0, count = 0, xpos = 0, xposa = 0, prev = 0;
	int ripple = 0, ripplep = 8;
	float x;

	if (load() < 0)
		return;
	unpack(pix);
	tsetpalarea(tpalette, 0, 256);
	init_troll(pix, tpalette);

	start = demo_clock();
	while (!dis_exit() && phase < 4) {
		t = (double)(demo_clock() - start) * 70 / freq;
		for (; done < (long)t && phase < 4; done++) {
			prev = xpos;
			switch (phase) {
			case 0:
				if (dis_muspos(&a, &b) &&
				    (a < 35 || (a == 35 && b <= 48)))
					break;
				phase = 1;
				count = 300;
				xpos = prev = xposa = 0;
				/* fall through */
			case 1:
				if (count > 0 && xpos != 320) {
					xpos += xposa / 4;
					if (xpos > 320)
						xpos = 320;
					else
						xposa++;
					count--;
					break;
				}
				phase = 2;
				count = 50;
				c = ripple = 0;
				ripplep = 8;
				/* fall through */
			case 2:
				if (count > 0) {
					if (ripplep > 1023)
						ripplep = 1024;
					else
						ripplep = ripplep * 5 / 4;
					xpos = 320 + sin1024[ripple & 1023] /
								ripplep;
					ripple += ripplep + 100;
					count--;
					if (c < 16) {
						tsetpalarea(tpalfade + c * 768,
									0, 256);
						c++;
					}
					break;
				}
				tsetpalarea(tpalette, 0, 256);
				phase = 3;
				count = 420;
				xpos = 320;
				/* fall through */
			case 3:
				a = dis_musplus();
				if (count > 0 && !(a > -6 && a < 16)) {
					count--;
					break;
				}
				phase = 4;
			}
		}
		x = xpos;
		if (phase == 1)		/* between the last frame and this */
			x = prev + (xpos - prev) * (float)(t - (long)t);
		draw_troll(vga_dac, x);
		swap_buffers();
	}
	/* the screen as troll_vga leaves it */
	vga_outpw(0x3d4, 0x0d | (xpos / 4) << 8);
	setpan(xpos);
}

void troll(void)
{
	if (dis_exit())
		return;
	if (vga_look())
		troll_vga();
	else
		troll_gl();
}
