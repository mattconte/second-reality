#ifndef U2_RAYSCRL_H_
#define U2_RAYSCRL_H_

#include <stddef.h>

/* gl.c */
void	rayscrl_gl_init(const unsigned char *pic, const unsigned char *pal,
			const unsigned char *font,
			const unsigned char *const pos[3], const size_t size[3]);
void	rayscrl_gl_draw(const unsigned char *dac, float place);

#endif
