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

/* Where the replayer is. order is an index into the order list. */
void	music_position(int *order, int *row);

/* The order list entry at an index (254 = +++, 255 = end), or -1 */
int	music_order_entry(int order);

/* Output samples played since music_play, and the mixing rate */
long	music_samples(void);
int	music_rate(void);

/* Player ticks played since music_play (STMIK's music frames) */
long	music_ticks(void);

#ifdef __cplusplus
}
#endif

#endif
