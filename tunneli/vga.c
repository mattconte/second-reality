/*
 * TUNNELI with -v, as TUN10.PAS drew it on the VGA of common/vga.c: mode
 * 13h, each ring 64 pixels plotted one at a time, each pixel first
 * erasing the one plotted in its place (its slot in oldpos) the frame
 * before. The circles (TUNNEL.DAT, pcalc) and the path's sines (SINIT.DAT)
 * are the original's tables, tunnel.bin and sinit.bin.
 */

#include <stdio.h>
#include <string.h>
#include "graphics.h"
#include "../dis/dis.h"
#include "vga.h"
#include "tun10.h"

#define VEKE 1060		/* frame count to exit */

static short pcalc[138][64][2];	/* x, y */
static struct {
	short sinit[4097], cosit[2049];
} tab;

static struct {
	unsigned short x, y;
	unsigned char c;
} putki[103];

static unsigned short oldpos[7501];

static int load(const char *name, void *buf, size_t size)
{
	FILE *f = fopen(name, "rb");
	size_t n = 0;

	if (f) {
		n = fread(buf, 1, size, f);
		fclose(f);
	}
	if (n != size) {
		fprintf(stderr, "tunneli: can't read %s\n", name);
		return -1;
	}
	return 0;
}

static void setrgb(int c, int r, int g, int b)
{
	vga_outp(0x3c8, c);
	vga_outp(0x3c9, r);
	vga_outp(0x3c9, g);
	vga_outp(0x3c9, b);
}

/* rows[y], y a word: the rows of the screen, 0 to 199; rows[200] and
   the arrays either side of rows (aa1 before, aa2 after) are 64000, past
   the screen, so the rings' pixels above and below it go off it */
static unsigned rowofs(unsigned short y)
{
	return y < 200 ? y * 320u : 64000;
}

int tunnel_vga(void)
{
	unsigned short sx = 0, sy = 0, frame = 0, frames = 1;
	unsigned short sade[103];
	int x, z, i, quit = 0;

	/* little endian words, as the tables were */
	if (load("tunnel.bin", pcalc, sizeof pcalc) < 0 ||
	    load("sinit.bin", &tab, sizeof tab) < 0)
		return 1;

	vga_setmode(0x13);
	for (x = 0; x <= 64; x++)
		setrgb(64 + x, 64 - x, 64 - x, 64 - x);
	for (x = 0; x <= 64; x++)
		setrgb(128 + x, (64 - x) * 3 / 4, (64 - x) * 3 / 4,
							(64 - x) * 3 / 4);
	setrgb(68, 0, 0, 0);
	setrgb(132, 0, 0, 0);
	setrgb(255, 0, 63, 0);

	memset(putki, 0, sizeof putki);
	memset(oldpos, 0, sizeof oldpos);

	/* waitr */
	frames = vga_frame();
	for (z = 0; z <= 100; z++)
		sade[z] = 16384 / (z * 7 + 95);

	while (!quit) {
		unsigned ry = 0;

		setrgb(0, 0, 0, 0);
		frames = vga_frame();
		for (x = 80; x >= 4; x--) {
			unsigned short bx = putki[x].x - putki[5].x;
			unsigned short by = putki[x].y - putki[5].y;
			/* round(x / 1.3), x / 1.3 never half way */
			unsigned char bbc = putki[x].c + (x * 10 + 6) / 13;
			short (*pcp)[2] = pcalc[sade[x]];

			if (bbc < 64)
				continue;
			for (i = 0; i < 64; i++, ry++) {
				unsigned short di;

				vga_write(oldpos[ry], 0);
				di = pcp[i][0] + bx;
				if (di <= 319) {
					di += rowofs(by + pcp[i][1]);
					vga_write(di, bbc);
				}
				/* off the side: the slot keeps the x, which
				   the next frame erases as an offset */
				oldpos[ry] = di;
			}
		}

		for (i = 1; i <= frames; i++) {
			putki[100].x = tab.cosit[sy & 2047] - tab.sinit[sy * 3 & 4095] -
							tab.cosit[sx & 2047];
			putki[100].y = tab.sinit[sx * 2 & 4095] - tab.cosit[sx & 2047] +
							tab.sinit[0];
			memmove(&putki[0], &putki[1], 100 * sizeof putki[0]);
			sy++;
			sx++;
			putki[99].c = (sy & 15) > 7 ? 128 : 64;
			if (frame >= VEKE - 102)
				putki[99].c = 0;
			if (frame == VEKE)
				quit = 1;
			else
				frame++;
			if (dis_exit())
				quit = 1;
			if (quit)
				break;
		}
	}
	return 0;
}
