#ifndef U2_CRED_H_
#define U2_CRED_H_

/* gl.c: drawing with OpenGL */
void	cred_gl_init(void);
void	cred_gl_screen(const unsigned char *pic, const unsigned char *text);
void	cred_gl_draw(const unsigned char *dac, float split, float pan);

#endif
