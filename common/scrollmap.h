#ifndef U2_SCROLLMAP_H_
#define U2_SCROLLMAP_H_

#include "srapi.h"

#include <stddef.h>

/*
 * For the scrollers FOREST and WATER drew through three position tables
 * (MNTSCRL, RAYSCRL): a map from the 320x200 screen to the text, for
 * drawing it with OpenGL at the window's resolution.
 *
 * A table has, for each pixel of the text (textw x texth, row by row), a
 * count and the screen offsets it covers (16 bits each). The three cover a
 * third of the screen's pixels each, in stripes, and are a third of a text
 * pixel apart along the text: table k shows text column c where the map
 * says c - k/3. The map is a weighted affine fit around each screen pixel
 * (averaging the tables' rounding out), filled in where that has too
 * little to go on.
 *
 * rgba gets, for each screen pixel, the text column and row whose middle
 * it is ((value + 256) * 64, 16 bits) and 65535 in blue where the text is
 * (the band the tables cover, closed over gaps of up to 2 * close pixels,
 * and the pixels of hide near it, which hide the text; hide may be NULL).
 * With regions, the fit takes only the covered pixels connected to the
 * one it's for, so separate pictures of the text (reflections) don't run
 * into each other.
 */
SR_API void	scroll_map(unsigned short *rgba, const unsigned char *const pos[3],
			const size_t size[3], int textw, int texth,
			const unsigned char *hide, int close, int regions);

#endif
