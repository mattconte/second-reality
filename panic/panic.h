#ifndef U2_PANIC_H_
#define U2_PANIC_H_

/* gl.c */
void	panic_gl_init(const unsigned char *pic, const unsigned char *pal);
void	panic_gl_band(const unsigned char *dac, float top, float height);

#endif
