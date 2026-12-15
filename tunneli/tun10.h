#ifndef U2_TUN10_H_
#define U2_TUN10_H_

struct bc {		/* each pixel */
	float x;
	float y;
};

struct rengas {		/* ring */
	float x, y;
	int c;
};

extern float sinit[4096];
extern float cosit[2048];

void draw_pixel(float, float, int);
void flush_pixels(void);
void init_opengl(void);
void ballgen(void);
void singen(void);
int tunnel_vga(void);

#endif
