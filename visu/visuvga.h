#ifndef VISUVGA_H_
#define VISUVGA_H_

/* VISU on the VGA (vga.c), for -v: avid.c and adraw.c call these when
   vga_look() */
void	visu_vga_init(int mode);
void	visu_vga_setswitch(int a, int b);
void	visu_vga_setpal(const char *pal);
void	visu_vga_clear(int c);
void	visu_vga_clearbg(const char *bg);
void	visu_vga_draw_polylist(polylist *l, polydata *d, fvlist *v,
			       pvlist *pv, nlist *n, int f);

#endif
