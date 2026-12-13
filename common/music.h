#ifndef U2_MUSIC_H_
#define U2_MUSIC_H_

/*
 * Second Reality's music, played by claudemod's replayer. dis/disc.c builds
 * the DIS music calls (dis_musplus etc.) on this.
 */

#ifdef __cplusplus
extern "C" {
#endif

/* Play a module from second/main, starting at an order (index into the
   order list, +++ markers included) and row, replacing what's playing.
   Returns 0, or -1 if it can't (no module, no audio); the part then runs
   without music. */
int	music_play(const char *name, int order, int row);

/* Opens the audio device, silent until music_play (which opens it if it
   isn't yet), for screcord: so the app has sound before it records */
void	music_open(void);

/* Keeps the music up with the demo clock; swap_buffers calls it every
   frame. Fast (-u, -t), that's what plays the music: rendered on the demo
   clock, it's time-stretched (pitch kept) to follow the demo in real time,
   about 0.12 s behind it. */
void	music_update(void);

/* The demo clock has gone fast (Space held) with the music playing live:
   from here it's rendered on the demo clock, as with -u */
void	music_go_fast(void);

/* Where the replayer is. order is an index into the order list. */
void	music_position(int *order, int *row);

/* The order list entry at an index (254 = +++, 255 = end), or -1 */
int	music_order_entry(int order);

/* Output samples played since music_play, and the mixing rate */
long	music_samples(void);
int	music_rate(void);

/* Player ticks played since music_play (STMIK's music frames) */
long	music_ticks(void);

/* The music overlay (O; common/music_overlay.cpp, claudemod's modoverlay),
   for debugging the music: the replayer's position and order list, each
   channel's scope, VU meter and state, and the pattern around the row
   playing, drawn with GL over the drawable (dw x dh, top left origin),
   title naming the part. Returns -1 if there's no music (always, the
   stub); a 0 x 0 drawable only asks. */
int	music_overlay_draw(int dw, int dh, const char *title);

/* The channel the overlay has key 0-8 (1-9) mute, shift for the 10th on;
   -1 if there's none */
int	music_overlay_channel(int key, int shift);

/* Mute or unmute a channel (0 up; kept across tunes) */
void	music_toggle_mute(int channel);

#ifdef __cplusplus
}
#endif

#endif
