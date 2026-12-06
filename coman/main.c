/*
 * 3DSINFLD, the flight over the sine wave field: a height field of two
 * summed wave tables (W1DTA/W2DTA), drawn a column at a time by casting a
 * ray out from the bottom of the screen, 160 columns 2 pixels wide, into
 * two pages in turn; it rises in at the start and sinks at the end.
 * COMAN/MAIN.C with ASM.ASM and THELOOP.INC on the VGA of common/vga.c.
 * Drawn with OpenGL, ray cast for each pixel of the window (present_gl,
 * gl.c), or with -v as the VGA shows it.
 */

#include <stdio.h>
#include <string.h>
#include "dis.h"
#include "graphics.h"
#include "vga.h"
#include "glplat.h"
#include "coman.h"

static unsigned char wave1[65536], wave2[65536];	/* W1DTA, W2DTA */
static unsigned char vbuf[65536];		/* 160 bytes a row */
static unsigned char palette[768];
static int flip;

/* For OpenGL: the view of the columns on the page the VGA shows (copied
   there at the last docopy): xw, yw, rcos, rsin, rcos2, rsin2, and the
   rise; none before the first */
static int gl, shown[6], shownrise, have;

static void present_gl(void)
{
	if (have)
		coman_gl_draw(vga_dac, shown, shownrise);
	else {
		glClearColor(0, 0, 0, 1);
		glClear(GL_COLOR_BUFFER_BIT);
	}
	swap_buffers();
}

static void setpalarea(const unsigned char *p, int start, int cnt)
{
	int a;

	vga_outp(0x3c8, start);
	for (a = 0; a < cnt * 3; a++)
		vga_outp(0x3c9, p[a]);
}

/* ASM.ASM inittwk: the palette black, unchained, byte addressed */
static void inittwk(void)
{
	unsigned a;

	vga_outp(0x3c8, 0);
	for (a = 0; a < 768; a++)
		vga_outp(0x3c9, 0);
	vga_outpw(0x3d4, 0x0014);
	vga_outpw(0x3d4, 0xe317);
	vga_outpw(0x3c4, 0x0604);
	vga_outpw(0x3c4, 0x0f02);
	for (a = 0; a < 0x10000; a++)
		vga_write(a, 0);
}

static int word(const unsigned char *t, unsigned at)
{
	return (short)(t[at & 0xffff] | t[(at + 1) & 0xffff] << 8);
}

/* THELOOP.INC: a column, from the bottom (bp) up. The ray steps out over
   the field (si, di along the wave tables); where the field is above the
   ray the column is drawn up, the ray rising, until the ray clears it.
   eax and ecx hold 16.16 values with their words swapped, so the adds
   carry the fraction into the integer with adc; the carries are kept. */
static void theloop(unsigned si, unsigned di, unsigned cx, unsigned dx,
							unsigned bp)
{
	const unsigned xs[3] = { 0, cx & 0xffff, (cx * 2) & 0xffff };
	const unsigned ys[3] = { 0, dx & 0xffff, (dx * 2) & 0xffff };
	uint32_t eax = 0, ecx = 0xec00fffa;
	int k, cf;

#define AX		((short)(eax & 0xffff))
#define ADD32(r, v)	do { uint32_t o_ = r; r += (v); cf = r < o_; } while (0)
#define ADC32(r, v)	do { uint64_t s_ = (uint64_t)r + (v) + cf; \
				r = (uint32_t)s_; cf = s_ >> 32; } while (0)
#define ADC16(r, v)	(r = (r & 0xffff0000) | ((r + (v) + cf) & 0xffff))
#define PUT(o)		(vbuf[(bp - (o)) & 0xffff] = dl)

	for (k = 0; k < THELOOP_STEPS; k++) {
		const struct theloop_step *t = &theloop_steps[k];
		int bx;
		unsigned char dl;

		si = (si + xs[t->sina]) & 0xffff;
		di = (di + ys[t->sina]) & 0xffff;
		bx = (short)(word(wave1, si) + word(wave2, di) + t->bxadd);
		if (AX >= bx)
			goto seeko;
		dl = ((bx + t->lea) & 0xff) >> 1;
		for (;;) {
			ADD32(eax, t->l); ADC16(eax, 0);
			PUT(0);
			if (AX >= bx) {
				cf = (eax & 0xffff) < (unsigned)(bx & 0xffff);
				goto seek1a;
			}
			ADD32(eax, t->l); ADC16(eax, 0);
			PUT(160);
			if (AX >= bx)
				goto seek2a;
			ADD32(eax, t->l); ADC16(eax, 0);
			PUT(320);
			ADD32(ecx, 0x1e000000); ADC16(ecx, 0);
			bp -= 160 * 3;
			if (AX >= bx)
				goto seeko;
		}
seek2a:
		bp -= 160;
		ADD32(ecx, 0x0a000000);
seek1a:
		ADC32(ecx, 0x0a000000);
		ADC16(ecx, 0);
		bp -= 160;
seeko:
		ADD32(eax, ecx);
		if (t->sina == 2)
			ADC32(eax, ecx);
		ADC16(eax, 0xffff);
	}
}

static void docol(int xw, int yw, int xa, int ya, int b)
{
	theloop(xw & ~1, yw & ~1, xa & ~1, ya & ~1, b);
}

/* ASM.ASM docopy: rows 60 to 199 of the columns to the page at base,
   from row 70 down (the rows above cleared), each column 2 pixels */
static void docopy(unsigned base)
{
	unsigned si = 60 * 160, di = base + 52 * 80, a;
	int y;

	vga_outpw(0x3c4, 0x0f02);
	for (a = 0; a < 18 * 80; a++)
		vga_write((di++) & 0xffff, 0);
	for (y = 0; y < 140; y++, si += 160, di += 80) {
		vga_outpw(0x3c4, 0x0302);
		for (a = 0; a < 80; a++)
			vga_write((di + a) & 0xffff, vbuf[si + a]);
		vga_outpw(0x3c4, 0x0c02);
		for (a = 0; a < 80; a++)
			vga_write((di + a) & 0xffff, vbuf[si + 80 + a]);
	}
	memset(vbuf + 68 * 160, 0, 30 * 160);
}

static void doit(void)
{
	int startrise = 160, frepeat = 1;
	int a, b, x, y, xa, ya, xw, yw, r;
	int rot2 = 0, rot = 0, rsin, rcos, xwav = 0, ywav = 0;
	int rsin2, rcos2;
	int frame = 0;

	vga_frame();
	while (!dis_exit() && dis_musplus() < 0)
		vga_poll();
	while (!dis_exit() && frame < 4444) {
		a = dis_musplus();
		if (a > -8 && a < 0)
			break;
		while (frepeat--) {
			if (a > -30 && a < 0) {
				if (startrise < 160)
					startrise += 1;
			}
			if (frame < 400 && startrise > 0) {
				if (frame == 4) {
					vga_frame();
					setpalarea(palette, 0, 256);
				}
				if (startrise > 0)
					startrise -= 1;
			}
		}
		rot2 += 4;
		rot += sin1024[rot2 & 1023] / 15;
		r = rot >> 3;
		rsin = sin1024[r & 1023];
		rcos = sin1024[(r + 256) & 1023];
		rsin2 = sin1024[(r + 177) & 1023];
		rcos2 = sin1024[(r + 177 + 256) & 1023];
		xw = xwav;
		yw = ywav;
		for (a = 0; a < 160; a++) {
			x = a - 80;
			y = 160;
			xa = (short)((x * rcos + y * rsin) / 256);
			ya = (short)((y * rcos2 - x * rsin2) / 256);
			b = (a & 1) * 80 + (a >> 1) + 199 * 160;
			docol(xw, yw, xa, ya, b);
			if (a == 80) {
				xwav = (short)(xwav + xa * 4);
				ywav = (short)(ywav + ya * 4);
			}
		}
		flip++;
		if (flip > 1)
			flip = 0;
		vga_outp(0x3d4, 0x0c);
		vga_outp(0x3d5, flip ? 0x00 : 0x80);
		frame += (frepeat = vga_frame());
		docopy((flip ? 0x8000 : 0) + 80 * startrise);
		if (gl) {
			shown[0] = xw;
			shown[1] = yw;
			shown[2] = rcos;
			shown[3] = rsin;
			shown[4] = rcos2;
			shown[5] = rsin2;
			shownrise = startrise;
			have = 1;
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
		fprintf(stderr, "coman: can't read %s\n", name);
		return -1;
	}
	return 0;
}

int main(int argc, char **argv)
{
	unsigned uc;
	int a, b;

	if (load("w1dta.bin", wave1, sizeof wave1) < 0 ||
	    load("w2dta.bin", wave2, sizeof wave2) < 0)
		return 1;
	if (init_graphics("Coman", argc, argv) < 0) {
		fprintf(stderr, "Can't init graphics\n");
		return 1;
	}
	dis_partstart();
	/* in the demo, after the +++ at order 92 */
	dis_music(1, 93, 0);
	vga_setmode(0x13);

	for (a = 0; a < 256; a++) {
		uc = (223 - a * 22 / 26) * 3;
		b = (230 - a) / 4;
		b += sin1024[a * 4 & 1023] / 32;
		if (b < 0) b = 0;
		if (b > 63) b = 63;
		palette[uc + 1] = b;
		b = (255 - a) / 3;
		if (b > 63) b = 63;
		palette[uc + 2] = b;
		b = a - 220;
		if (b < 0) b = -b;
		if (b > 40) b = 40;
		b = 40 - b;
		palette[uc + 0] = b / 3;
	}
	for (a = 0; a < 768 - 16 * 3; a++) {
		b = palette[a] * 9 / 6;
		palette[a] = b > 63 ? 63 : b;
	}
	for (a = 0; a < 24; a++) {
		uc = (255 - a) * 3;
		b = a - 4;
		if (b < 0) b = 0;
		palette[uc + 0] = b / 2;
		palette[uc + 1] = 0;
		palette[uc + 2] = 0;
	}
	palette[0] = palette[1] = palette[2] = 0;
	/* (colors 240-255 came from COMBG, left out of the build; the field
	   only uses 0-127) */

	vga_frame();
	setpalarea(palette, 0, 256);
	inittwk();
	vga_frame();
	setpalarea(palette, 0, 256);

	gl = !vga_look();
	if (gl) {
		coman_gl_init(wave1, wave2);
		vga_set_present(present_gl);
	}
	doit();
	vga_set_present(NULL);
	return 0;
}
