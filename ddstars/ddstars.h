#ifndef U2_DDSTARS_H_
#define U2_DDSTARS_H_

/* gl.c: drawing with OpenGL */
void	ddstars_gl_init(const unsigned char *text);
void	ddstars_gl_stars(int e, int f, const float *s, int n);
void	ddstars_gl_draw(const unsigned char *dac, int top, int bottom,
							int row, int ax);

#endif
