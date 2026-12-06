/*
 * PAM, the explosion over the landscape: 40 frames of animation, delta
 * coded, every 4 retraces into the two mode X pages in turn, the palette
 * flashing white at the start and fading to white at the end. PAM/OUTTAA.C
 * with its ASMYT.ASM, COPPER.ASM and TWEAK.ASM on the VGA of common/vga.c.
 * Drawn with OpenGL, the screen upscaled with xBR (xbr_vga_present), or
 * with -v as the VGA shows it.
 */

#include <stdio.h>
#include <string.h>
#include "dis.h"
#include "graphics.h"
#include "vga.h"
#include "xbr.h"

static unsigned char memblock[324625];	/* OUT.ANI: the frames */
static unsigned char pal[768 * 64];	/* PAL.INC, then 63 steps to white */

static const int wfade[100] = {
	63,32,16,8,4,2,1,0,0,0,
	0,0,0,0,0,0,0,0,0,0,
	0,0,0,0,0,0,0,0,0,0,
	1,2,4,6,9,14,20,28,37,46,
	56,63,63,63,63,63,63,63,63,63,63,63,63,63,63,63,63,63,63
};

/* COPPER.ASM */
static volatile int frame_count;
static const unsigned char *cop_pal;
static int do_pal;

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
}

static void tw_setpalette(const unsigned char *p)
{
	int a;

	vga_outp(0x3c8, 0);
	for (a = 0; a < 768; a++)
		vga_outp(0x3c9, p[a]);
}

static void tw_setstart(unsigned start)
{
	vga_outpw(0x3d4, 0x0d | (start & 0xff) << 8);
	vga_outpw(0x3d4, 0x0c | (start & 0xff00));
}

/* ASMYT.ASM: the next frame, from aseg on, into the page at scseg.
   Bytes: 0 ends the frame (the next starts on a paragraph), negative
   skips that many pixels, n > 0 is a run of n pixels of the color after
   it. Pixels go along the 320 pixel rows, 4 to a byte of the planes. */
static unsigned aseg;

static void ulosta_frame(unsigned page)
{
	unsigned di = 0, n;
	int al;

	while ((al = (signed char)memblock[aseg++]) != 0) {
		if (al < 0) {
			di -= al;
			continue;
		}
		for (n = 0; n < (unsigned)al; n++, di++) {
			vga_outpw(0x3c4, 0x02 | (1 << (di & 3)) << 8);
			vga_write(page + (di >> 2), memblock[aseg]);
		}
		aseg++;
	}
	aseg = (aseg + 15) & ~15u;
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
		fprintf(stderr, "pam: can't read %s\n", name);
		return -1;
	}
	return 0;
}

int main(int argc, char **argv)
{
	int a, b, f = 0, p = 0;

	if (load("out.bin", memblock, sizeof memblock) < 0 ||
	    load("pal.bin", pal, 768) < 0)
		return 1;
	if (init_graphics("Pam", argc, argv) < 0) {
		fprintf(stderr, "Can't init graphics\n");
		return 1;
	}

	dis_partstart();
	/* in the demo, after the ships; it waits for order 13 */
	dis_music(0, 12, 19);

	for (a = 1; a < 64; a++)
		for (b = 0; b < 768; b++)
			pal[a * 768 + b] = (63 * a + (64 - a) * pal[b]) / 64;

	while (dis_sync() < 10 && !dis_exit())
		;
	/* (tw_waitvr: the palette went in during the retrace) */
	tw_setpalette(&pal[768 * 63]);
	tw_opengraph();
	if (!vga_look())
		xbr_vga_present(pal);
	aseg = 0;
	vga_setcopper(2, copper2);
	frame_count = 0;
	while (!dis_exit() && f++ < 45) {
		while (frame_count < 4)
			vga_frame();
		frame_count = 0;
		if (f <= 40) {
			if (p) {
				p = 0;
				ulosta_frame(0x4000);
				tw_setstart(16384);
			} else {
				p = 1;
				ulosta_frame(0);
				tw_setstart(0);
			}
		}
		cop_pal = &pal[768 * wfade[f]];
		do_pal = 1;
	}
	vga_setcopper(2, NULL);
	xbr_vga_present(NULL);
	return 0;
}
