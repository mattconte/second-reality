#include <stdio.h>
//#include <conio.h>
#include <stdlib.h>
#include <string.h>
#include "../dis/dis.h"
#include "glenz.h"
#include "vga.h"

//static char *vram=(char *)0xa0000000L;

static char *bg;

extern void zoom(char *to,char *from,int factor);

extern int sin1024[];

static char pal1[768];
static char pal2[768];

/* Closes the title picture BEGLOGO left on the screen (320x400, 80 bytes
   a line, its color 255 black): black comes down from the top to line 260
   and up from the bottom to line 274, where the plate lands, as the
   colors fade to gray. On the VGA of common/vga.c. */
static void vfill(int y, int color)
{
	int x;

	for (x = 0; x < 80; x++)
		vga_write(y * 80 + x, color);
}

/* Run alone, the screen BEGLOGO (beg/main.c) ends on: its title picture,
   from beg/pic.bin, 320x400 unchained, the palette's first 169 colors set
   (and a third of 170), the rest white but 255 black. Its picture format
   and READP.C, as beg/main.c reads it. */
static int picword(const unsigned char *p)
{
	return (short)(p[0] | p[1] << 8);
}

static void readp(unsigned char *dest, int row, const unsigned char *src)
{
	const unsigned char *end;
	int a;

	if (row == -1) {
		memcpy(dest, src + 16, picword(src + 6) * 3);
		return;
	}
	if (row >= picword(src + 4))
		return;
	src += picword(src + 8) * 16;
	while (row--)
		src += picword(src) + 2;
	end = src + 2 + picword(src);
	for (src += 2; src < end; src++) {
		if (*src & 0x80) {
			for (a = *src++ & 0x7f; a > 0; a--)
				*dest++ = *src;
		} else
			*dest++ = *src;
	}
}

void	begtitle()
{
	static unsigned char pic[44575], palette[768], row[640];
	FILE	*f = fopen("../beg/pic.bin", "rb");
	size_t	n = 0;
	int	a, pl, x, y;

	if (f) {
		n = fread(pic, 1, sizeof pic, f);
		fclose(f);
	}
	if (n != sizeof pic) {
		fprintf(stderr, "glenz: can't read ../beg/pic.bin\n");
		return;
	}
	vga_setmode(0x13);
	vga_outpw(0x3c4, 0x0604);
	vga_outpw(0x3d4, 0x0014);
	vga_outpw(0x3d4, 0xe317);
	vga_outp(0x3d4, 9);
	vga_outp(0x3d5, vga_inp(0x3d5) & ~0x80 & ~31);
	vga_inp(0x3da);
	vga_outp(0x3c0, 0x11);		/* black border */
	vga_outp(0x3c0, 255);
	vga_outp(0x3c0, 0x20);

	readp(palette, -1, pic);
	for (y = 0; y < 400; y++) {
		readp(row, y, pic);
		for (pl = 0; pl < 4; pl++) {
			vga_outpw(0x3c4, 0x02 | 0x100 << pl);
			for (x = 0; x < 80; x++)
				vga_write(y * 80 + x, row[x * 4 + pl]);
		}
	}
	vga_outp(0x3c8, 0);
	for (a = 0; a < 255 * 3; a++)
		vga_outp(0x3c9, a < 254 * 2 ? palette[a] : 63);
	for (a = 0; a < 3; a++)
		vga_outp(0x3c9, 0);
}

void	zoomer2()
{
	int	a,b,c,y;
	int	frame=0;
	int	zly,zy,zya;
	int	zly2,zy2;

	vga_outpw(0x3c4, 0x0f02);
	vga_outp(0x3c7,0);
	for(a=0;a<768;a++) pal1[a]=vga_inp(0x3c9);

	zy=0; zya=0; zly=0;
	zy2=0; zly2=0;
	frame=0;
	while(!dis_exit())
	{
		if(zy==260) break;
		zly=zy;
		zya++;
		zy+=zya/4;
		if(zy>260) zy=260;
		for(y=zly;y<=zy;y++)
			vfill(y, 255);
		zly2=zy2;
		zy2=125*zy/260;
		for(y=zly2;y<=zy2;y++)
			vfill(399-zy2+y-zly2, 255);
		c=frame;
		if(c>32) c=32;
		b=32-c;
		for(a=0;a<128*3;a++)
		{
			pal2[a]=(pal1[a]*b+30*c)>>5;
		}
		frame++;
		vga_frame();
		vga_outp(0x3c8,0);
		for(a=0;a<128*2;a++) vga_outp(0x3c9,pal2[a]);	/* setpalarea */
	}

	vga_outp(0x3c8,0);
	vga_outp(0x3c9,0);
	vga_outp(0x3c9,0);
	vga_outp(0x3c9,0);

	for(y=0;y<=399;y++)
		vfill(y, 0);
}

void	zoomer1(char *pic)
{
	int	dist=320,q;
	int	y1,y2,z1,z2,yd;
	int	y,__attribute__ ((unused)) z,f=0,frame=0;
	int	rot;
	bg=pic;
	for(y=199;y>=0;y--)
	{
		memmove(bg+326*y,bg+320*y,320);
		memset(bg+326*y+320,0,4);
	}
	for(q=0;q<70;q++) dis_waitb();
	for(q=0;q<320;q++) 
	{
		bg[200*326+q]=7;
	}
	while(/*!kbhit() && */frame<=128)
	{
		q=(int)((long)frame*(long)frame/128L)*2;
		dist=320-(320-245)*frame/128;
		rot=768-q;
		y1=102+sin1024[rot&1023]*25/64;
		z1=400+sin1024[(rot+256)&1023]*25/64;
		y2=102+sin1024[(rot+512)&1023]*25/64;
		z2=400+sin1024[(rot+768)&1023]*25/64;
		// convert z to scale
		z1=(int)((long)dist*400L/(long)z1);
		z2=(int)((long)dist*400L/(long)z2);
		if(y1<y2)
		{
			yd=y2-y1;
			q=frame/20;
			y1-=q;
			for(y=y1-5;y<y1;y++) if(y>=0 && y<=199) 
			{
				//memset(vram+y*320,0,320);
			}
			for(y=0;y<q;y++) 
			{
				//if(y1>=0) zoom(vram+(y1)*320,bg+200*326,z1);
				y1++;
			}
			for(y=0;y<yd;y++)
			{
				z=((long)y*(long)z2+((long)yd-(long)y)*(long)z1)/(long)yd;
				q=(200L*(long)y/(long)yd);
				//zoom(vram+(y+y1)*320,bg+q*326,z);
			}
			for(y=y2;y<y2+5;y++)
			{
				//if(y>=0 && y<=199) memset(vram+y*320,0,320);
			}
		}
		if(f<35) f++;
		frame+=dis_waitb();
	}
}

