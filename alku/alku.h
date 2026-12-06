#ifndef U2_ALKU_H_
#define U2_ALKU_H_

/* TWEAK.ASM */
void	tw_opengraph(void);
void	tw_putpixel(int x, int y, int color);
int	tw_getpixel(int x, int y);
void	tw_setpalette(const unsigned char *pal);

/* COPPER.ASM */
extern volatile int frame_count;
extern const unsigned char *cop_pal;
extern int do_pal;
extern int cop_start;
extern int cop_scrl;
extern int cop_dofade;
extern unsigned char fadepal[768 * 2];
extern const int *cop_fadepal;
void	init_copper(void);
void	close_copper(void);

/* ASMYT.ASM */
void	ascrolltext(int scrl, const int *text);
void	outline(const unsigned char *src, unsigned dest);

/* gl.c */
void	alku_gl_init(const unsigned char *land, const unsigned char *pal);
void	alku_gl_draw(const unsigned char *text, const unsigned char *dac,
								float scroll);

#endif
