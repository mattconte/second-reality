/*
 * ENDLOGO, the end picture: after the city the screen is white, the
 * picture (320x400) fades in from white, holds until 16 rows before the
 * music's +++ at order 27, then fades to black. END/END.C with its
 * READP.C and ASM.ASM on the VGA of common/vga.c. Drawn with OpenGL, the
 * screen upscaled with xBR (xbr_vga_present), or with -v as the VGA shows
 * it.
 */

#include <stdio.h>
#include <string.h>
#include "dis.h"
#include "graphics.h"
#include "vga.h"
#include "xbr.h"

static unsigned char pic[45884];	/* _PIC.OBK (PIC.UH) */

static unsigned char pal2[768];
static unsigned char palette[768];
static unsigned char rowbuf[640];

static int word(const unsigned char *p)
{
	return (short)(p[0] | p[1] << 8);
}

/* READP.C */
static void readp(unsigned char *dest, int row, const unsigned char *src)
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

/* ASM.ASM */
static void lineblit(unsigned dest, const unsigned char *row)
{
	int pl, x;

	for (pl = 0; pl < 4; pl++) {
		vga_outpw(0x3c4, 0x02 | 0x100 << pl);
		for (x = 0; x < 80; x++)
			vga_write(dest + x, row[x * 4 + pl]);
	}
}

/* (count * 2 bytes from start, as the original: 170 colors for 255) */
static void setpalarea(const unsigned char *p, int start, int count)
{
	int a;

	vga_outp(0x3c8, start);
	for (a = 0; a < count * 2 + start; a++)
		vga_outp(0x3c9, p[a]);
}

static void white(void)
{
	int a;

	vga_outp(0x3c8, 0);
	for (a = 0; a < 768 - 3; a++)
		vga_outp(0x3c9, 63);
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
		fprintf(stderr, "endlogo: can't read %s\n", name);
		return -1;
	}
	return 0;
}

int main(int argc, char **argv)
{
	int a, c, y;

	if (load("pic.bin", pic, sizeof pic) < 0)
		return 1;
	if (init_graphics("Endlogo", argc, argv) < 0) {
		fprintf(stderr, "Can't init graphics\n");
		return 1;
	}

	dis_partstart();
	/* where U2.ASM restarts the music for it when the city is skipped */
	dis_music(0, 25, 0);

	/* the mode the city left (U2.ASM's mode 13h and inittwk when it
	   doesn't run): 320x200 unchained, byte addressed, the city faded
	   to white */
	vga_setmode(0x13);
	vga_outpw(0x3c4, 0x0604);
	vga_outpw(0x3d4, 0x0014);
	vga_outpw(0x3d4, 0xe317);
	white();

	vga_inp(0x3da);
	vga_outp(0x3c0, 0x11);		/* black border */
	vga_outp(0x3c0, 255);
	vga_outp(0x3c0, 0x20);
	vga_frame();
	white();
	/* start 0, 400 lines */
	vga_outpw(0x3d4, 0x000c);
	vga_outpw(0x3d4, 0x000d);
	vga_outp(0x3d4, 9);
	vga_outp(0x3d5, vga_inp(0x3d5) & ~0x80 & ~31);
	vga_outp(0x3c0, 0x11);
	vga_outp(0x3c0, 0);
	vga_outp(0x3c0, 32);
	vga_frame();
	white();
	for (a = 0; a < 32 && !dis_exit(); a++)
		vga_frame();

	readp(palette, -1, pic);
	for (y = 0; y < 400; y++) {
		readp(rowbuf, y, pic);
		lineblit(y * 80, rowbuf);
	}
	if (!vga_look())
		xbr_vga_present(palette);

	for (c = 0; c <= 128 && !dis_exit(); c++) {
		for (a = 0; a < 768 - 3; a++)
			pal2[a] = ((128 - c) * 63 + palette[a] * c) / 128;
		vga_frame();
		setpalarea(pal2, 0, 255);
	}
	for (a = 0; a < 5000 && !dis_exit(); a++) {
		vga_frame();
		if (dis_musplus() > -16)
			break;
	}
	for (c = 63; c >= 0 && !dis_exit(); c--) {
		for (a = 0; a < 768 - 3; a++)
			pal2[a] = (palette[a] * c) / 64;
		vga_frame();
		setpalarea(pal2, 0, 255);
	}
	xbr_vga_present(NULL);
	return 0;
}
