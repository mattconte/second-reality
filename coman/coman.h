#ifndef U2_COMAN_H_
#define U2_COMAN_H_

#include <stdint.h>

struct theloop_step {
	int sina;		/* 1, or 2 from step 64 on */
	int bxadd;		/* added to the wave height */
	int lea;		/* color: (height + lea) / 2 */
	uint32_t l;		/* the ray's rise per row, words swapped */
};

#define THELOOP_STEPS	128

extern const int sin1024[1024];
extern const struct theloop_step theloop_steps[THELOOP_STEPS];

/* gl.c */
void	coman_gl_init(const unsigned char *w1, const unsigned char *w2);
void	coman_gl_draw(const unsigned char *dac, const int *view, int rise);

#endif
