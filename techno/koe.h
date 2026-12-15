#ifndef U2_KOE_H_
#define U2_KOE_H_

void initinterference(void);
void dointerference(void);
void dointerference2(void);
void redraw_interference(const unsigned char *);
extern unsigned char interpal[16 * 3];
void asmbox(int, float, float, float, float, float, float, float, float);
void setpalarea(char *, int, int);
void change_plane(void);
void troll(void);
int koe_vga(void);	/* vga.c: -v */

#endif
