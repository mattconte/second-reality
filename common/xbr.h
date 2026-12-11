#ifndef U2_XBR_H_
#define U2_XBR_H_

#include "srapi.h"

#include "glplat.h"

/*
 * Hyllian's xBR-lv2 for a paletted picture, as a GLSL function for the
 * parts that upscale the VGA's pictures (alku, pam):
 *
 *   vec3 xbr(vec2 p)
 *
 * is the picture at p (in its pixels, the pixel q covering q to q + 1),
 * upscaled, edges smoothed over a pixel of the window. The shader defines
 * before it:
 *
 *   float xbr_index(vec2 q)	the color index of pixel q (whole numbers)
 *   vec3 xbr_color(float l)	the color shown for index l (the DAC's)
 *   vec3 xbr_pic(float l)	the color xBR decides on for l: the picture's
 *				own, so the edges hold still while the
 *				palette fades
 *
 * xbr_fragment_shader compiles head, the function and main in that order.
 */
SR_API GLuint	xbr_fragment_shader(const char *head, const char *main);

/* The same with a second copy of the function after the first, every name
   in it starting with prefix instead of xbr (prefix(p), prefix_index...),
   for a shader upscaling two pictures */
SR_API GLuint	xbr_fragment_shader2(const char *head, const char *prefix,
							const char *main);

/*
 * Show the VGA's screen in a 256 color mode (vga_pixels) upscaled with
 * xBR, the colors through the DAC: the presenter (vga_set_present) for the
 * parts drawn with OpenGL that way (pam, beg, glenz's opening). xBR finds
 * the edges on pal's colors (256, 6 bit components), the picture's own,
 * so they hold still while the DAC fades. NULL shows the VGA as it was.
 */
SR_API void	xbr_vga_present(const unsigned char *pal);

#endif
