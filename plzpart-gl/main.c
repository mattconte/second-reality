#include <stdio.h>
#include "../dis/dis.h"
#include "graphics.h"
#include "opengl.h"
#include "common.h"
#include "vga.h"

extern void plz();
extern void vect();
int plz_vga(void);

/* PLZ.C's timetable, in music frames: each drops the plasma off the
   screen (64 frames) and brings in the next. The original went on to a
   fourth at 2259, but with the +++ at order 67 that falls after the cube
   has to start; the part ends with the third drop, before order 68. */
static const int timetable[3] = { 64*6*2-45, 64*6*4-45, 64*6*5-45 };

int main(int argc, char **argv)
{
	int plasma = 0, drop = -1, t = 0;

	dis_partstart();
	if (init_graphics("Plzpart", argc, argv) < 0) {
		fprintf(stderr, "Can't init graphics\n");
		return -1;
	};

	/* the original waits for the +++ at order 61 */
	dis_music(1, 62, 0);

	/* with -v, as the original drew it */
	if (vga_look())
		return plz_vga();

	if (init_opengl() < 0)
		return 1;

	while (!dis_exit() && dis_musplus() < 0)
		dis_waitb();
	dis_setmframe(0);

	while (!dis_exit()) {
		int n = dis_waitb();

		if (drop < 0 && dis_getmframe() > timetable[plasma])
			drop = 0;
		draw_bg(plasma, t, drop);
		swap_buffers();
		t += n;
		if (drop >= 0) {
			drop += n;
			if (drop > 64) {
				if (plasma == 2)
					break;
				plasma++;
				t = 0;
				drop = -1;
			}
		}
	}
	return 0;
}
