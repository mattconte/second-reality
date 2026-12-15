#ifndef U2_VGA_H_
#define U2_VGA_H_

#include "srapi.h"

/*
 * A VGA for the parts ported from DOS as they were: the 256 KB of video
 * memory in four planes, the registers the parts program (sequencer map
 * mask, clocking and memory mode, graphics set/reset and read map, CRTC
 * start, offset, scan lines, byte/dword mode and line compare, attribute
 * palette, pel panning and mode, the DAC) and the 70 Hz retrace with DIS's
 * copper routines. The window shows the 400 scan lines the registers
 * describe: 320 pixels in the 256 color modes and 0x0d, 640 in 0x0e.
 *
 * Port I/O goes through vga_outp/vga_outpw/vga_inp, video memory (segment
 * A000) through vga_write/vga_read, so a part reads much as it did.
 */

/* the planes, for parts that copy whole planes */
extern SR_DATA unsigned char vga_mem[4][65536];

/* int 10h: mode 0x13 (320x200 256 colors, chained), 0x0d or 0x0e (320
   or 640x200 16 colors, planar; load the DAC's first 64 colors) or 0x03
   (text: shown black) */
SR_API void	vga_setmode(int mode);

/* The VGA as the program started: text mode, memory and DAC cleared, no
   coppers (for second, starting a part that doesn't follow the one before) */
SR_API void	vga_reset(void);

SR_API void	vga_outp(int port, int value);
SR_API void	vga_outpw(int port, int value);	/* index in the low byte */
SR_API int	vga_inp(int port);

/* A000:offset, through the map mask (or chain 4) and the read map */
SR_API void	vga_write(unsigned offset, int value);
SR_API int	vga_read(unsigned offset);

/* The DAC directly: 256 colors, 6 bits a component */
extern SR_DATA unsigned char vga_dac[768];

/* DIS's copper routines (dis_setcopper): 0 after the display starts,
   1 before the retrace (set the start address here), 2 in the retrace */
SR_API void	vga_setcopper(int n, void (*routine)(void));

/* Show the screen with fn instead (after the coppers, when there were
   retraces; it swaps the buffers), or as the VGA does again with NULL;
   vga_reset sets NULL. For parts drawn with OpenGL from the VGA's state. */
SR_API void	vga_set_present(void (*fn)(void));

/* Fast (-u), show the screen at only every nth retrace (1, as reset, all):
   the clock jumps over the rest, so the part goes n times as fast */
SR_API void	vga_fast_skip(int n);
/* Show each screen as the mean of it and the last retrace's (0, as reset,
   off): for a part that alternates two screens each retrace, which a CRT
   showed as one, blended. Not fast, it shows a frame for each of the
   display's, cross-faded between the last two retraces' by the time, a
   retrace late (vga_frame and vga_poll show them while waiting), as a
   display that isn't 70 Hz would otherwise drop or repeat retraces */
SR_API void	vga_blend(int on);

/* The screen in a 256 color mode as color indices, 320 a row, a row for
   each the CRTC shows (scan lines shown twice count once): returns the
   rows, 200 or 400, or 0 in other modes or with the screen split */
SR_API int	vga_pixels(unsigned char *pix);

/* Run the retraces that are due, coppers and all, and show the screen if
   there were any; returns how many (0 if none yet) */
SR_API int	vga_poll(void);

/* Wait for the next retrace, then as vga_poll; returns the retraces run */
SR_API int	vga_frame(void);

#endif
