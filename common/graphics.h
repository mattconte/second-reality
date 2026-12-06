#ifndef U2_GRAPHICS_H_
#define U2_GRAPHICS_H_

#include <SDL_stdinc.h>

#ifdef __cplusplus
extern "C" {
#endif

int init_graphics(char *, int, char **);
void projection(void);
void swap_buffers(void);
void clear_screen(void);
void poll_event(void);

int adjust_framerate(void);
void set_fps(float);

/* For second (demo.c): the right and left arrow keys call hook with 1 and
   -1 (from wherever the part polls; the hook may longjmp out) */
void set_skip_hook(void (*hook)(int));
/* -v: parts drawn at full resolution where the original drew in
   VGA modes (alku, pam, beg, plzcube, techno, panic, mntscrl,
   rayscrl, coman, jplogo, end, cred, endscrl, ddstars) draw as the
   original did instead */
int vga_look(void);

/* The demo's clock, in SDL performance counter units: the real one, or
   with -u (and -t until its time) a virtual one that waits jump forward,
   each frame shown taking 1/70 s of it, so the demo runs as fast as it
   can draw. Everything timing the parts or the music reads it. */
Uint64 demo_clock(void);
Uint64 demo_clock_freq(void);
int demo_fast(void);			/* running unthrottled now */
void demo_wait_until(Uint64 t);
void demo_delay(Uint32 ms);
Uint32 demo_ticks(void);		/* ms since init_graphics */
void demo_spin(void);			/* in a busy-wait: a moment passes */

#ifdef __cplusplus
}
#endif

#endif
