#ifndef U2_MNTSCRL_H_
#define U2_MNTSCRL_H_

#include <stddef.h>

/* gl.c */
void	mntscrl_gl_init(const unsigned char *hill, const unsigned char *pal,
			const unsigned char *text,
			const unsigned char *const pos[3], const size_t size[3]);
void	mntscrl_gl_draw(const unsigned char *dac, float s, int on);

#endif
