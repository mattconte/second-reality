#ifndef U2_PLZCUBE_H_
#define U2_PLZCUBE_H_

extern const int sinit[1287];		/* kosinit is sinit + 256 */
extern const short rata[136 * 8];
extern const short splinecoef[1024];

/* plzvga.c: the cube on the VGA, at the original 320x134 (-v) */
void plzcube_vga(void);

#endif
