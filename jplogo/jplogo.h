#ifndef U2_JPLOGO_H_
#define U2_JPLOGO_H_

/* gl.c: drawing with OpenGL */
void	jplogo_gl_init(const unsigned char (*pic)[186]);
void	jplogo_gl_draw(const unsigned char *dac, float y1, float y2,
								float xsc);

#endif
