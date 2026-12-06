#ifndef U2_GLENZ_H_
#define U2_GLENZ_H_

void cglenzdone(void);
void begtitle(void);
void zoomer2(void);
void zoomer1(char *);

void init_opengl(void);
void draw_poly(int *);
void draw_fc(void);
void draw_fc_rows(float, float, float, float);
void setrgb(int, int, int, int);
void getrgb(int, char *);
void blend_alpha(void);
void blend_color(void);

#endif
