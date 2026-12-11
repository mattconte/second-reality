#ifndef U2_GRAPHICS_H_
#define U2_GRAPHICS_H_

#include "srapi.h"

#include <SDL_stdinc.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Opens the window (the first time; then names it for the part) from
   the options (usage in demo.c); -1 if they're wrong */
SR_API int init_graphics(char *, int, char **);
/* where the options init_graphics took end in its argv */
SR_API int graphics_optind(void);

/* the size the parts render at (-s; 1280x960) */
extern SR_DATA int window_width, window_height;

SR_API void projection(void);
SR_API void swap_buffers(void);
SR_API void clear_screen(void);
SR_API void poll_event(void);

SR_API int adjust_framerate(void);
SR_API void set_fps(float);

/* For second (demo.c): the right and left arrow keys call hook with 1 and
   -1 (from wherever the part polls; the hook may longjmp out) */
SR_API void set_skip_hook(void (*hook)(int));
/* -v: parts drawn at full resolution where the original drew in
   VGA modes (alku, pam, beg, plzcube, techno, panic, mntscrl,
   rayscrl, coman, jplogo, end, cred, endscrl, ddstars) draw as the
   original did instead */
SR_API int vga_look(void);

/* The demo's clock, in SDL performance counter units: the real one, or
   with -u (and -t until its time) a virtual one that waits jump forward,
   each frame shown taking 1/70 s of it, so the demo runs as fast as it
   can draw. Everything timing the parts or the music reads it. */
SR_API Uint64 demo_clock(void);
SR_API Uint64 demo_clock_freq(void);
SR_API int demo_fast(void);			/* running unthrottled now */
SR_API void demo_wait_until(Uint64 t);
SR_API void demo_delay(Uint32 ms);
SR_API Uint32 demo_ticks(void);		/* ms since init_graphics */
SR_API void demo_spin(void);			/* in a busy-wait: a moment passes */

#ifdef __cplusplus
}
#endif

#endif
