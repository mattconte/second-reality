#ifndef U2_ENDSCRL_H_
#define U2_ENDSCRL_H_

/* gl.c: drawing with OpenGL */
void	endscrl_gl_init(void);
void	endscrl_gl_line(int n, const unsigned char *line);
void	endscrl_gl_draw(const unsigned char *dac, float place);

#endif
