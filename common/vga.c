#include <stdio.h>
#include <string.h>
#include <SDL.h>
#include "glplat.h"
#include "u2gl.h"
#include "graphics.h"
#include "vga.h"

unsigned char vga_mem[4][65536];
unsigned char vga_dac[768];

static int textmode = 1;
static unsigned char seq[8], gc[9], crtc[0x19], attr[0x15];
static int seqi, gci, crtci, attri, attrflip;
static int dacw, dacr, dacc;
static unsigned char latch[4];
static void (*copper[3])(void);
static void (*presenter)(void);
static int fast_skip = 1, skipped;	/* vga_fast_skip */
static int blend;			/* vga_blend */
static unsigned char blend_prev[640 * 400 * 3];	/* the last retrace's screen */
/* blending: the frames (each two retraces' mean) at the last two retraces,
   shown between them on the display's clock */
static unsigned char frame_prev[640 * 400 * 3], frame_cur[640 * 400 * 3];
static Uint64 last_show;


void vga_setmode(int mode)
{
	int i;

	memset(seq, 0, sizeof seq);
	memset(gc, 0, sizeof gc);
	memset(crtc, 0, sizeof crtc);
	memset(attr, 0, sizeof attr);
	attrflip = 0;
	textmode = mode != 0x13 && mode != 0x0e && mode != 0x0d;
	if (textmode)
		return;

	memset(vga_mem, 0, sizeof vga_mem);
	seq[2] = 0x0f;			/* all planes */
	crtc[0x07] = 0x1f;		/* line compare bit 8 */
	crtc[0x18] = 0xff;		/* no split */
	if (mode == 0x0e || mode == 0x0d) {
		/* 640x200 (0x0e) or 320x200 (0x0d, half the dot clock) 16
		   colors, planar: the attribute palette, and the BIOS's 64 EGA
		   colors in the DAC */
		static const unsigned char pal[16] = {
			0, 1, 2, 3, 4, 5, 0x14, 7,
			0x38, 0x39, 0x3a, 0x3b, 0x3c, 0x3d, 0x3e, 0x3f
		};

		seq[4] = 0x06;
		gc[6] = 0x05;
		crtc[0x09] = 0xc0;	/* 2 scan lines a row */
		seq[1] = mode == 0x0d ? 0x09 : 0x01;
		crtc[0x13] = mode == 0x0d ? 0x14 : 0x28; /* 40/80 bytes a row */
		crtc[0x17] = 0xe3;	/* byte mode */
		memcpy(attr, pal, sizeof pal);
		attr[0x10] = 0x01;
		attr[0x12] = 0x0f;
		for (i = 0; i < 64; i++) {
			vga_dac[i * 3 + 0] = (i >> 2 & 1) * 42 + (i >> 5 & 1) * 21;
			vga_dac[i * 3 + 1] = (i >> 1 & 1) * 42 + (i >> 4 & 1) * 21;
			vga_dac[i * 3 + 2] = (i & 1) * 42 + (i >> 3 & 1) * 21;
		}
		return;
	}
	seq[4] = 0x0e;			/* chain 4 */
	gc[5] = 0x40;
	crtc[0x09] = 0x41;		/* 2 scan lines a row, line compare bit 9 */
	crtc[0x13] = 0x28;		/* 320 bytes a row */
	crtc[0x14] = 0x40;		/* dword mode */
	crtc[0x17] = 0xa3;
	attr[0x10] = 0x41;
}

void vga_reset(void)
{
	vga_setmode(0x03);
	memset(vga_mem, 0, sizeof vga_mem);
	memset(vga_dac, 0, sizeof vga_dac);
	memset(copper, 0, sizeof copper);
	presenter = NULL;
	fast_skip = 1;
	blend = 0;
	seqi = gci = crtci = attri = 0;
	dacw = dacr = dacc = 0;
}

void vga_outp(int port, int value)
{
	value &= 0xff;
	switch (port) {
	case 0x3c4: seqi = value & 7; break;
	case 0x3c5: seq[seqi] = value; break;
	case 0x3ce: gci = value < 9 ? value : 8; break;
	case 0x3cf: gc[gci] = value; break;
	case 0x3d4: crtci = value < 0x19 ? value : 0x18; break;
	case 0x3d5: crtc[crtci] = value; break;
	case 0x3c0:
		if (!attrflip)
			attri = value & 0x1f;
		else if (attri < 0x15)
			attr[attri] = value;
		attrflip ^= 1;
		break;
	case 0x3c7: dacr = value * 3; dacc = 0; break;
	case 0x3c8: dacw = value * 3; dacc = 0; break;
	case 0x3c9:
		vga_dac[dacw + dacc] = value & 63;
		if (++dacc == 3) {
			dacc = 0;
			dacw = (dacw + 3) % 768;
		}
		break;
	}
}

void vga_outpw(int port, int value)
{
	vga_outp(port, value);
	vga_outp(port + 1, value >> 8);
}

int vga_inp(int port)
{
	int v;

	switch (port) {
	case 0x3c5: return seq[seqi];
	case 0x3cf: return gc[gci];
	case 0x3d5: return crtc[crtci];
	case 0x3c9:
		v = vga_dac[dacr + dacc];
		if (++dacc == 3) {
			dacc = 0;
			dacr = (dacr + 3) % 768;
		}
		return v;
	case 0x3da:
		/* resets the attribute flip-flop; parts wait for the retrace
		   with vga_frame */
		attrflip = 0;
		return 0;
	}
	return 0xff;
}

void vga_write(unsigned offset, int value)
{
	int p;

	offset &= 0xffff;
	if (seq[4] & 8) {			/* chain 4 */
		p = offset & 3;
		if (seq[2] & (1 << p))
			vga_mem[p][offset & ~3u] = value;
		return;
	}
	for (p = 0; p < 4; p++) {
		if (!(seq[2] & (1 << p)))
			continue;
		if ((gc[5] & 3) == 1)		/* write mode 1: the latches */
			vga_mem[p][offset] = latch[p];
		else if (gc[1] & (1 << p))	/* set/reset */
			vga_mem[p][offset] = gc[0] & (1 << p) ? 0xff : 0;
		else
			vga_mem[p][offset] = value;
	}
}

int vga_read(unsigned offset)
{
	int p;

	offset &= 0xffff;
	if (seq[4] & 8)
		return vga_mem[offset & 3][offset & ~3u];
	for (p = 0; p < 4; p++)
		latch[p] = vga_mem[p][offset];
	return vga_mem[gc[4] & 3][offset];
}

void vga_setcopper(int n, void (*routine)(void))
{
	if (n >= 0 && n < 3)
		copper[n] = routine;
}

/* The screen: 400 scan lines of 640 pixels, as the CRTC fetches them;
   in the 256 color modes (attribute mode bit 6) 320 pixels, each shown
   twice, in the 16 color modes a bit of each plane through the attribute
   palette, 320 shown twice with the half dot clock (sequencer 1 bit 3) */
static void put(unsigned char *rgb, int c)
{
	const unsigned char *p = vga_dac + 3 * c;

	rgb[0] = p[0] * 255 / 63;
	rgb[1] = p[1] * 255 / 63;
	rgb[2] = p[2] * 255 / 63;
}

static void scan(unsigned char *rgb)
{
	int lc = crtc[0x18] | (crtc[0x07] & 0x10) << 4 | (crtc[0x09] & 0x40) << 3;
	int lines = ((crtc[0x09] & 0x1f) + 1) << (crtc[0x09] >> 7);
	int shift = crtc[0x14] & 0x40 ? 2 : crtc[0x17] & 0x40 ? 0 : 1;
	int vga256 = attr[0x10] & 0x40;
	int pan = vga256 ? (attr[0x13] & 7) >> 1 : attr[0x13] & 7;
	unsigned row = crtc[0x0c] << 8 | crtc[0x0d];
	int s, x, sub = 0, split = 0;

	for (s = 0; s < 400; s++) {
		if (s > lc && !split) {
			split = 1;
			row = 0;
			sub = 0;
			if (attr[0x10] & 0x20)
				pan = 0;
		}
		if (vga256) {
			for (x = 0; x < 320; x++) {
				int px = x + pan;
				unsigned a = ((row + (px >> 2)) << shift) & 0xffff;

				put(rgb, vga_mem[px & 3][a]);
				memcpy(rgb + 3, rgb, 3);
				rgb += 6;
			}
		} else {
			int half = seq[1] & 8;	/* half dot clock: 320 */

			for (x = 0; x < (half ? 320 : 640); x++) {
				int px = x + pan, p, c = 0;
				unsigned a = ((row + (px >> 3)) << shift) & 0xffff;

				for (p = 0; p < 4; p++)
					c |= (vga_mem[p][a] >> (7 - (px & 7)) & 1) << p;
				c = attr[c & attr[0x12]];
				/* color select: bits 6-7, and 4-5 with mode bit 7 */
				put(rgb, (attr[0x14] & 0x0c) << 4 |
					(attr[0x10] & 0x80 ?
					 (attr[0x14] & 3) << 4 | (c & 15) : c & 63));
				if (half) {
					memcpy(rgb + 3, rgb, 3);
					rgb += 3;
				}
				rgb += 3;
			}
		}
		if (++sub == lines) {
			sub = 0;
			row += crtc[0x13] * 2;
		}
	}
}

int vga_pixels(unsigned char *pix)
{
	int lc = crtc[0x18] | (crtc[0x07] & 0x10) << 4 | (crtc[0x09] & 0x40) << 3;
	int lines = ((crtc[0x09] & 0x1f) + 1) << (crtc[0x09] >> 7);
	int shift = crtc[0x14] & 0x40 ? 2 : crtc[0x17] & 0x40 ? 0 : 1;
	int pan = (attr[0x13] & 7) >> 1;
	unsigned row = crtc[0x0c] << 8 | crtc[0x0d];
	int rows, x, y;

	if (textmode || !(attr[0x10] & 0x40) || lc < 399 ||
	    (lines != 1 && lines != 2))
		return 0;
	rows = 400 / lines;
	for (y = 0; y < rows; y++, row += crtc[0x13] * 2) {
		for (x = 0; x < 320; x++) {
			int px = x + pan;

			*pix++ = vga_mem[px & 3][((row + (px >> 2)) << shift) &
								0xffff];
		}
	}
	return rows;
}

static const char vertex_shader[] =
"uniform mat4 pMatrix;\n"
"uniform mat4 uMatrix;\n"
"attribute vec4 aPosition;\n"
"attribute vec2 aTexPosition;\n"
"varying vec2 vTexPosition;\n"
"\n"
"void main() {\n"
"    gl_Position = pMatrix * uMatrix * aPosition;\n"
"    vTexPosition = aTexPosition;\n"
"}\n";

static const char fragment_shader[] =
"precision mediump float;\n"
"uniform sampler2D uTexture;\n"
"varying vec2 vTexPosition;\n"
"\n"
"void main() {\n"
"    gl_FragColor = texture2D(uTexture, vTexPosition);\n"
"}\n";

void vga_set_present(void (*fn)(void))
{
	presenter = fn;
}

/* the screen as the VGA shows it now, into rgb (640x400) */
static void scan_screen(unsigned char *rgb)
{
	if (textmode)
		memset(rgb, 0, 640 * 400 * 3);
	else
		scan(rgb);
}

void vga_blend(int on)
{
	if (on && !blend) {
		scan_screen(blend_prev);
		memcpy(frame_prev, blend_prev, sizeof frame_prev);
		memcpy(frame_cur, blend_prev, sizeof frame_cur);
	}
	blend = on;
}

void vga_fast_skip(int n)
{
	fast_skip = n > 1 ? n : 1;
}

/* rgb (640x400) on the window */
static void show(const unsigned char *rgb)
{
	static struct u2gl_program prog;
	static GLuint tex;
	static float obj[12] = {
		0, 0, 0,   320, 0, 0,   0, 400, 0,   320, 400, 0
	};
	static float tc[8] = { 0, 1,  1, 1,  0, 0,  1, 0 };

	if (!prog.program) {
		u2gl_create_program(&prog,
			u2gl_compile_fragment_shader(fragment_shader),
			u2gl_compile_vertex_shader(vertex_shader));
		u2gl_projection(0, 320, 0, 400, &prog);
		glGenTextures(1, &tex);
		glBindTexture(GL_TEXTURE_2D, tex);
		glTexImage2D(GL_TEXTURE_2D, 0, GL_RGB, 640, 400, 0, GL_RGB,
						GL_UNSIGNED_BYTE, NULL);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
	}

	glBindFramebuffer(GL_FRAMEBUFFER, 0);
	glViewport(0, 0, window_width, window_height);
	glDisable(GL_BLEND);
	glUseProgram(prog.program);
	glActiveTexture(GL_TEXTURE0);
	glBindTexture(GL_TEXTURE_2D, tex);
	glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
	glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, 640, 400, GL_RGB,
						GL_UNSIGNED_BYTE, rgb);
	u2gl_set_tex_coords(tc);
	u2gl_draw_textured_triangle_strip(&prog, obj, 4);
	swap_buffers();
}

/* The 70 Hz retrace clock */
static Uint64 next;

/* blending, on the display's clock (not fast): between the last two
   retraces' frames as far as the time is between them, a retrace late, so
   a display that isn't 70 Hz shows each step of a moving picture instead
   of dropping or repeating some */
static int smooth(void)
{
	return blend && !presenter && !demo_fast();
}

static void show_between(void)
{
	static unsigned char rgb[640 * 400 * 3];
	Uint64 period = demo_clock_freq() / 70, now = demo_clock();
	Uint64 t = now + period > next ? now + period - next : 0;
	int w = t >= period ? 256 : (int)(t * 256 / period), i;

	for (i = 0; i < (int)sizeof rgb; i++)
		rgb[i] = (unsigned char)((frame_prev[i] * (256 - w) +
					  frame_cur[i] * w + 128) >> 8);
	last_show = now;
	show(rgb);
}

static void present(void)
{
	static unsigned char rgb[640 * 400 * 3];

	if (fast_skip > 1 && demo_fast() && ++skipped % fast_skip)
		return;
	if (presenter) {
		presenter();
		return;
	}
	scan_screen(rgb);
	if (blend) {
		/* the mean of this retrace's screen and the last one's */
		int i;

		memcpy(frame_prev, frame_cur, sizeof frame_prev);
		for (i = 0; i < (int)sizeof rgb; i++) {
			int c = rgb[i];

			frame_cur[i] = (unsigned char)((c + blend_prev[i] + 1) >> 1);
			blend_prev[i] = (unsigned char)c;
		}
		if (!demo_fast()) {
			show_between();
			return;
		}
		show(frame_cur);
		return;
	}
	show(rgb);
}

int vga_poll(void)
{
	Uint64 period = demo_clock_freq() / 70;
	Uint64 now = demo_clock();
	int n, i, c;

	if (!next)
		next = now;
	if (now < next) {
		/* blending: a frame for each of the display's (the swap waits
		   for it), not more than 240 a second */
		if (smooth() && now - last_show >= demo_clock_freq() / 240)
			show_between();
		else
			demo_spin();
		return 0;
	}
	n = 1 + (int)((now - next) / period);
	next += n * period;
	if (n > 70)			/* a long pause: don't race to catch up */
		n = 70;
	for (i = 0; i < n; i++) {
		for (c = 0; c < 3; c++)
			if (copper[c])
				copper[c]();
		/* blending: the retrace before the one shown */
		if (blend && i == n - 2 && !presenter)
			scan_screen(blend_prev);
	}
	present();
	return n;
}

int vga_frame(void)
{
	int n;

	if (smooth() && next) {
		/* showing frames until the retrace */
		while ((n = vga_poll()) == 0)
			;
		return n;
	}
	if (next)
		demo_wait_until(next);
	return vga_poll();
}
