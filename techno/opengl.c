#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <math.h>
#include "glplat.h"
#include "resource.h"
#include "u2gl.h"
#include "graphics.h"
#include "opengl.h"
#include "xbr.h"

/* uRings: the band number for a distance in the ring pictures, k / 512 in
   16 bits, 4096 a row over distances 0-384 (to the far corner, 377) */
#define RINGS_SIZE	"4096"
#define RINGS_N		4096
#define RINGS_PER_PIXEL	"10.6666667"	/* RINGS_N / 384 */
#define RINGS_MAX	384.0f
#define RINGS_SCALE	"512"

static int view_width;
static int view_height;

static struct u2gl_program triangle_program;
static struct u2gl_program doitfb_program;
static struct u2gl_program doit_program;
static struct u2gl_program vga_program;

static GLuint framebuffer = 0;

extern int window_width;
extern int window_height;

float obj[12];		/* up to 4 vertices (draw_quad) */

float fb_obj[12] = {
	0.0f, 0.0f, 0.0f,
	320.0f, 0.0f, 0.0f,
	0.0f, 200.0f, 0.0f,
	320.0f, 200.0f, 0.0f
};

static const char vertex_shader[] =
"uniform mat4 pMatrix;\n"
"uniform mat4 uMatrix;\n"
"attribute vec4 aPosition;\n"
"varying vec3 vPosition;\n"
"\n"
"void main(){\n"
"    mat4 Matrix = pMatrix * uMatrix;\n"
"    vec4 position = Matrix * aPosition;\n"
"    gl_Position = position;\n"
"    vPosition = vec3(position);\n"
"}\n";

static const char fragment_shader[] =
"precision mediump float;\n"
"uniform vec4 uColor;\n"
"varying vec3 vPosition;\n"
"\n"
"void main() {\n"
"    gl_FragColor = uColor;\n"
"}\n";

static const char vertex_shader_texture[] =
"uniform mat4 pMatrix;\n"
"uniform mat4 uMatrix;\n"
"attribute vec4 aPosition;\n"
"varying vec3 vPosition;\n"
"attribute vec2 aTexPosition;\n"
"varying vec2 vTexPosition;\n"
"\n"
"void main() {\n"
"    mat4 Matrix = pMatrix * uMatrix;\n"
"    vec4 position = Matrix * aPosition;\n"
"    gl_Position = position;\n"
"    vTexPosition = aTexPosition;\n"
"    vPosition = vec3(position);\n"
"}\n";

#if 0 /* unused: goes with init_texture below */
static const char fragment_shader_texture[] =
"precision mediump float;\n"
"uniform sampler2D uTexture;\n"
"uniform vec4 uColor;\n"
"varying vec3 vPosition;\n"
"varying vec2 vTexPosition;\n"
"\n"
"void main() {\n"
"    gl_FragColor = texture2D(uTexture, vTexPosition).rgba;\n"
"}\n";
#endif

static const char fragment_shader_doitfb[] =
"precision mediump float;\n"
"uniform sampler2D uTexture;\n"
"uniform vec4 uColor;\n"
"varying vec3 vPosition;\n"
"varying vec2 vTexPosition;\n"
"\n"
"void main() {\n"
"    const vec4 color0 = vec4(0.332,0.301,0.395,1.0);\n"
"    const vec4 color1 = vec4(0.457,0.395,0.523,1.0);\n"
"    const vec4 color2 = vec4(0.602,0.555,0.664,1.0);\n"
//"    const vec4 color2 = vec4(1.0,0.0,0.0,1.0);\n"
"    const vec4 color3 = vec4(0.742,0.695,0.809,1.0);\n"
//"    const vec4 color3 = vec4(0.0,1.0,0.0,1.0);\n"
"    float c = texture2D(uTexture, vTexPosition).r;\n"
"    if (c > 0.1) { if (c < 0.3) gl_FragColor = color0;\n"
"    else if (c < 0.45) gl_FragColor = color1;\n"
"    else if (c < 0.52) gl_FragColor = color2;\n"
"    else gl_FragColor = color3;\n"
     /* uColor brightens on the beat (koe.c's curpal palettes) */
"    gl_FragColor = vec4(min(gl_FragColor.rgb * uColor.rgb, 1.0), 1.0); }\n"
"    else gl_FragColor = texture2D(uTexture, vTexPosition).rgba;\n"
"}\n";

static const char fragment_shader_doit[] =
"precision mediump float;\n"
"uniform vec4 uColor;\n"
"varying vec3 vPosition;\n"
"\n"
"void main() {\n"
"    gl_FragColor = vec4(1.0,0.0,0.0,1.0);\n"
"}\n";

/* The interference: the two ring pictures, each a quarter of a mirrored
   640x400 picture, make a 16-color index into the palette (the band
   picture's 8 colors, and 8 on where the over rings are). The band
   picture is at uScrn (the CRT start), the over rings at uOver, their
   scan lines shifted by a sine (uWave: power, phase, and whether they're
   drawn at all).

   At full resolution, the pictures are bands of the distance from the
   corner the quarters meet at: uRings holds the band number for a
   distance (init_rings), so the bands are worked out for each pixel of
   the window, their edges smoothed over a pixel, and the over rings wave
   smoothly down the screen. With -v (uVga), as the VGA showed them: the
   pictures' 320x200 pixels, the wave a whole pixel a scan line. */
static const char fragment_shader_vga[] =
"precision highp float;\n"
"uniform sampler2D uCircle;\n"
"uniform sampler2D uCircle2;\n"
"uniform sampler2D uPal;\n"
"uniform sampler2D uRings;\n"
"uniform vec2 uScrn;\n"
"uniform vec2 uOver;\n"
"uniform vec3 uWave;\n"
"uniform vec2 uSize;\n"
"uniform float uVga;\n"
"varying vec3 vPosition;\n"
"\n"
"const float PI2 = 6.2831853;\n"
"\n"
"float quad(sampler2D t, vec2 v) {\n"
"    vec2 q = vec2(v.x < 320.0 ? v.x : 639.0 - v.x,\n"
"                  v.y < 200.0 ? v.y : 399.0 - v.y);\n"
"    return floor(texture2D(t, (q + 0.5) / vec2(320.0, 200.0)).r * 255.0 + 0.5);\n"
"}\n"
"\n"
"vec3 color(float c) {\n"
"    return texture2D(uPal, vec2((c + 0.5) / 16.0, 0.5)).rgb;\n"
"}\n"
"\n"
"/* the band at v in the 640x400 picture: pixel x was at distance 320 - x\n"
"   (x - 319 mirrored) from the corner, so a pixel's center is half a\n"
"   pixel further out */\n"
"float band(vec2 v, float row) {\n"
"    float r = length(abs(v - vec2(320.0, 200.0)) + 0.5);\n"
"    return texture2D(uRings, vec2((r * " RINGS_PER_PIXEL " + 0.5) / " RINGS_SIZE ".0,\n"
"                                  row)).r * " RINGS_SCALE ".0;\n"
"}\n"
"\n"
"/* the bands either side of the nearest edge and how much of the pixel\n"
"   is in the outer one */\n"
"vec3 edge(float k) {\n"
"    float b = floor(k + 0.5);\n"
"    float a = b < 0.5 ? 1.0 :\n"
"        clamp((k - b) / max(fwidth(k), 1e-4) + 0.5, 0.0, 1.0);\n"
"    return vec3(max(b - 1.0, 0.0), b, a);\n"
"}\n"
"\n"
"vec3 rings(float b1, float b2) {\n"
"    return color(mod(b1, 8.0) + 8.0 * mod(b2, 2.0));\n"
"}\n"
"\n"
"void main() {\n"
"    vec2 s = vec2(gl_FragCoord.x, uSize.y - gl_FragCoord.y)\n"
"             * vec2(320.0, 200.0) / uSize;\n"
"    if (uVga > 0.5) {\n"
"        s = floor(s);\n"
"        float c = quad(uCircle, s + uScrn);\n"
"        if (uWave.z > 0.5) {\n"
	     /* power0[power][sin1024[...] >> 3], the sine 9 entries
		further on each line (koea.asm @@cp1) */
"            float a = (uWave.y + 9.0 * (s.y + 1.0)) * PI2 / 1024.0;\n"
"            float sn = floor(floor(255.0 * sin(a) + 0.5) / 8.0);\n"
"            float sh = sn * uWave.x / 15.0;\n"
"            sh = sh < 0.0 ? ceil(sh) : floor(sh);\n"
"            c += 8.0 * quad(uCircle2, vec2(s.x + uOver.x + sh, s.y + uOver.y));\n"
"        }\n"
"        gl_FragColor = vec4(color(c), 1.0);\n"
"        return;\n"
"    }\n"
"    vec3 e1 = edge(band(s + uScrn, 0.25));\n"
"    vec3 e2 = vec3(0.0, 0.0, 1.0);\n"
"    if (uWave.z > 0.5) {\n"
	 /* (scan line y's sine is at y + 1; its middle is at y + 0.5) */
"        float a = (uWave.y + 9.0 * (s.y + 0.5)) * PI2 / 1024.0;\n"
"        float sh = 255.0 * sin(a) / 8.0 * uWave.x / 15.0;\n"
"        e2 = edge(band(vec2(s.x + uOver.x + sh, s.y + uOver.y), 0.75));\n"
"    }\n"
"    vec3 lo = mix(rings(e1.x, e2.x), rings(e1.y, e2.x), e1.z);\n"
"    vec3 hi = mix(rings(e1.x, e2.y), rings(e1.y, e2.y), e1.z);\n"
"    gl_FragColor = vec4(mix(lo, hi, e2.z), 1.0);\n"
"}\n";


static float tex_coords[] = {
	0.0f, 1.0f,
	1.0f, 1.0f,
	0.0f, 0.0f,
	1.0f, 0.0f
};

//static int doitfb_location;
//static int interfb_location;

static GLuint circle_tex[2], pal_tex, rings_tex;
static int uScrn_location, uOver_location, uWave_location, uSize_location;

static float color[256][4];

#define CC 256

void setrgb(int c, int r, int g, int b)
{
	color[c][0] = (float)r / CC;
	color[c][1] = (float)g / CC;
	color[c][2] = (float)b / CC;
	color[c][3] = 0.5f;
}

void getrgb(int c, char *p)
{
	p[0] = color[c][0] * CC;
	p[1] = color[c][1] * CC;
	p[2] = color[c][2] * CC;
}

static float doit_boost[4] = { 1, 1, 1, 1 };

/* The beat flash: koe.c's palette c of 16, each brighter than the last */
void set_doit_flash(int c)
{
	doit_boost[0] = (10 + c) / 10.0f;
	doit_boost[1] = (10 + c * 7 / 9) / 10.0f;
	doit_boost[2] = (10 + c * 5 / 9) / 10.0f;
}

void draw_doitfb()
{
	glBindFramebuffer(GL_FRAMEBUFFER, 0);
	glUseProgram(doitfb_program.program);
	u2gl_set_color(&doitfb_program, doit_boost);
	u2gl_draw_textured_triangle_strip(&doitfb_program, fb_obj, 4);
}

void draw_doit()
{
	glBindFramebuffer(GL_FRAMEBUFFER, framebuffer);
	glUseProgram(doit_program.program);
	u2gl_draw_triangle_strip(&doit_program, fb_obj, 4);
}

/* An 8-bit texture of a 320x200 ring picture, one pixel per byte: the
   color bits of bit planes planes, 40 bytes each per row */
static GLuint ring_texture(const unsigned char *pic, int planes)
{
	static unsigned char pix[320 * 200];
	GLuint tex;
	int x, y, p;

	for (y = 0; y < 200; y++) {
		const unsigned char *row = pic + y * 40 * planes;

		for (x = 0; x < 320; x++) {
			int c = 0;

			for (p = 0; p < planes; p++)
				c |= ((row[p * 40 + x / 8] >> (7 - x % 8)) & 1) << p;
			pix[y * 320 + x] = c;
		}
	}
	glGenTextures(1, &tex);
	glBindTexture(GL_TEXTURE_2D, tex);
	glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
	glTexImage2D(GL_TEXTURE_2D, 0, GL_LUMINANCE, 320, 200, 0,
				GL_LUMINANCE, GL_UNSIGNED_BYTE, pix);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
	return tex;
}

/* A ring picture's pixel: the color bits of its planes */
static int ring_pixel(const unsigned char *pic, int planes, int x, int y)
{
	const unsigned char *row = pic + y * 40 * planes;
	int p, c = 0;

	for (p = 0; p < planes; p++)
		c |= ((row[p * 40 + x / 8] >> (7 - x % 8)) & 1) << p;
	return c;
}

/*
 * The band number of a ring picture for distances from the corner. The
 * pictures are bands of the distance from (320, 200), where the quarters
 * meet: every pixel at one distance has one color, the first band 0 and
 * each further out the next (mod 8, or mod 2 for circle2). So each band
 * starts halfway between the last distance with the color before and the
 * first with its own, and the band number is smooth in between: k at the
 * start of band k, from 0 at the corner.
 */
static void ring_bands(const unsigned char *pic, int planes,
							unsigned short *row)
{
	static signed char at[320 * 320 + 200 * 200 + 1];
	static float start[512];
	int x, y, d, n = 0, cur = -1, last = 0, i;

	memset(at, -1, sizeof at);
	for (y = 0; y < 200; y++)
		for (x = 0; x < 320; x++)
			at[(320 - x) * (320 - x) + (200 - y) * (200 - y)] =
						ring_pixel(pic, planes, x, y);
	start[n++] = 0;
	for (d = 0; d < (int)sizeof at; d++) {
		if (at[d] < 0)
			continue;
		if (cur >= 0 && at[d] != cur && n < 512)
			start[n++] = (sqrtf(last) + sqrtf(d)) / 2;
		cur = at[d];
		last = d;
	}

	for (i = 0, x = 0; i < RINGS_N; i++) {
		float r = i * RINGS_MAX / RINGS_N, k;

		while (x + 1 < n && start[x + 1] <= r)
			x++;
		if (x + 1 < n)
			k = x + (r - start[x]) / (start[x + 1] - start[x]);
		else		/* past the last start: as wide as the last band */
			k = x + (r - start[x]) / (start[x] - start[x - 1]);
		row[i] = k * 65535 / 512;
	}
}

static void init_rings(void)
{
	extern const unsigned char circle[], circle2[];
	static unsigned short k[2][RINGS_N];

	ring_bands(circle, 3, k[0]);
	ring_bands(circle2, 1, k[1]);
	glActiveTexture(GL_TEXTURE4);
	glGenTextures(1, &rings_tex);
	glBindTexture(GL_TEXTURE_2D, rings_tex);
	glPixelStorei(GL_UNPACK_ALIGNMENT, 2);
	glTexImage2D(GL_TEXTURE_2D, 0, GL_LUMINANCE16, RINGS_N, 2, 0,
				GL_LUMINANCE, GL_UNSIGNED_SHORT, k);
	glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
	glActiveTexture(GL_TEXTURE0);
}

static void init_vga(void)
{
	extern const unsigned char circle[], circle2[];
	GLuint v, f;

	v = u2gl_compile_vertex_shader(vertex_shader);
	f = u2gl_compile_fragment_shader(fragment_shader_vga);
	u2gl_create_program(&vga_program, f, v);
	u2gl_projection(0, view_width, 0, view_height, &vga_program);

	glUseProgram(vga_program.program);
	glUniform1i(glGetUniformLocation(vga_program.program, "uCircle"), 1);
	glUniform1i(glGetUniformLocation(vga_program.program, "uCircle2"), 2);
	glUniform1i(glGetUniformLocation(vga_program.program, "uPal"), 3);
	glUniform1i(glGetUniformLocation(vga_program.program, "uRings"), 4);
	glUniform1f(glGetUniformLocation(vga_program.program, "uVga"),
								vga_look());
	uScrn_location = glGetUniformLocation(vga_program.program, "uScrn");
	uOver_location = glGetUniformLocation(vga_program.program, "uOver");
	uWave_location = glGetUniformLocation(vga_program.program, "uWave");
	uSize_location = glGetUniformLocation(vga_program.program, "uSize");

	/* not on unit 0, where the doit effect's framebuffer texture is */
	glActiveTexture(GL_TEXTURE1);
	circle_tex[0] = ring_texture(circle, 3);
	circle_tex[1] = ring_texture(circle2, 1);
	init_rings();
	glActiveTexture(GL_TEXTURE1);

	glGenTextures(1, &pal_tex);
	glBindTexture(GL_TEXTURE_2D, pal_tex);
	glTexImage2D(GL_TEXTURE_2D, 0, GL_RGB, 16, 1, 0, GL_RGB,
				GL_UNSIGNED_BYTE, NULL);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
	glActiveTexture(GL_TEXTURE0);
}

void draw_interference(const unsigned char *pal, int scrnx, int scrny,
	int overx, int overy, int power, int phase, int over)
{
	unsigned char rgb[16 * 3];
	int i;

	for (i = 0; i < 16 * 3; i++)
		rgb[i] = pal[i] * 255 / 63;

	glBindFramebuffer(GL_FRAMEBUFFER, 0);
	glUseProgram(vga_program.program);
	glActiveTexture(GL_TEXTURE1);
	glBindTexture(GL_TEXTURE_2D, circle_tex[0]);
	glActiveTexture(GL_TEXTURE2);
	glBindTexture(GL_TEXTURE_2D, circle_tex[1]);
	glActiveTexture(GL_TEXTURE3);
	glBindTexture(GL_TEXTURE_2D, pal_tex);
	glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
	glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, 16, 1, GL_RGB,
				GL_UNSIGNED_BYTE, rgb);
	glActiveTexture(GL_TEXTURE4);
	glBindTexture(GL_TEXTURE_2D, rings_tex);
	glActiveTexture(GL_TEXTURE0);

	glUniform2f(uScrn_location, scrnx, scrny);
	glUniform2f(uOver_location, overx, overy);
	glUniform3f(uWave_location, power, phase, over);
	glUniform2f(uSize_location, window_width, window_height);
	glDisable(GL_BLEND);
	u2gl_draw_triangle_strip(&vga_program, fb_obj, 4);
	glEnable(GL_BLEND);
}

/* The troll: its 320x400 picture of 256 colors in the right half of a
   640x400 screen shown from xpos (troll.c) */
/* The troll upscaled with xBR (common/xbr.c), its choices on the
   picture's own palette, the colors (flashing) through the DAC; the
   screen is 320x400 (y down), the picture's left edge at 320 - uX,
   black to its left (index -1) */
static const char troll_head[] =
"precision highp float;\n"
"uniform sampler2D uPic;\n"
"uniform sampler2D uTrollPal;\n"
"uniform sampler2D uPicPal;\n"
"uniform vec2 uSize;\n"
"uniform float uX;\n"
"varying vec3 vPosition;\n"
"\n"
"float xbr_index(vec2 p) {\n"
"    if (p.x < 0.0 || p.x >= 320.0)\n"
"        return -1.0;\n"
"    p.y = clamp(p.y, 0.0, 399.0);\n"
"    return floor(texture2D(uPic, (p + 0.5) / vec2(320.0, 400.0)).r\n"
"                 * 255.0 + 0.5);\n"
"}\n"
"\n"
"vec3 xbr_color(float l) {\n"
"    if (l < 0.0)\n"
"        return vec3(0.0);\n"
"    return texture2D(uTrollPal, vec2((l + 0.5) / 256.0, 0.5)).rgb;\n"
"}\n"
"\n"
"vec3 xbr_pic(float l) {\n"
"    if (l < 0.0)\n"
"        return vec3(0.0);\n"
"    return texture2D(uPicPal, vec2((l + 0.5) / 256.0, 0.5)).rgb;\n"
"}\n"
"\n";

static const char troll_main[] =
"void main() {\n"
"    vec2 s = vec2(gl_FragCoord.x, uSize.y - gl_FragCoord.y)\n"
"             * vec2(320.0, 400.0) / uSize;\n"
"    float x = s.x + uX - 320.0;\n"
"    if (x < -3.0) {\n"
"        gl_FragColor = vec4(0.0, 0.0, 0.0, 1.0);\n"
"        return;\n"
"    }\n"
"    gl_FragColor = vec4(xbr(vec2(x, s.y)), 1.0);\n"
"}\n";

static struct u2gl_program troll_program;
static GLuint troll_tex[3];	/* picture, DAC, picture's palette */
static int uX_location, uTrollSize_location;

void init_troll(const unsigned char *pic, const unsigned char *pal)
{
	GLuint v, f;
	unsigned char rgb[768];
	int i;

	for (i = 0; i < 768; i++)
		rgb[i] = (pal[i] & 63) * 255 / 63;

	v = u2gl_compile_vertex_shader(vertex_shader);
	f = xbr_fragment_shader(troll_head, troll_main);
	u2gl_create_program(&troll_program, f, v);
	u2gl_projection(0, view_width, 0, view_height, &troll_program);
	glUseProgram(troll_program.program);
	glUniform1i(glGetUniformLocation(troll_program.program, "uPic"), 5);
	glUniform1i(glGetUniformLocation(troll_program.program, "uTrollPal"),
									6);
	glUniform1i(glGetUniformLocation(troll_program.program, "uPicPal"),
									7);
	uX_location = glGetUniformLocation(troll_program.program, "uX");
	uTrollSize_location = glGetUniformLocation(troll_program.program,
								"uSize");

	glGenTextures(3, troll_tex);
	for (i = 0; i < 3; i++) {
		glActiveTexture(GL_TEXTURE5 + i);
		glBindTexture(GL_TEXTURE_2D, troll_tex[i]);
		glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
		if (i == 0)
			glTexImage2D(GL_TEXTURE_2D, 0, GL_LUMINANCE, 320, 400,
				0, GL_LUMINANCE, GL_UNSIGNED_BYTE, pic);
		else
			glTexImage2D(GL_TEXTURE_2D, 0, GL_RGB, 256, 1, 0,
					GL_RGB, GL_UNSIGNED_BYTE,
					i == 2 ? rgb : NULL);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER,
								GL_NEAREST);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER,
								GL_NEAREST);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S,
							GL_CLAMP_TO_EDGE);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T,
							GL_CLAMP_TO_EDGE);
	}
	glActiveTexture(GL_TEXTURE0);
}

/* The screen from xpos, through the DAC (6 bit components) */
void draw_troll(const unsigned char *dac, float xpos)
{
	unsigned char rgb[768];
	int i;

	for (i = 0; i < 768; i++)
		rgb[i] = (dac[i] & 63) * 255 / 63;
	glBindFramebuffer(GL_FRAMEBUFFER, 0);
	glViewport(0, 0, window_width, window_height);
	glUseProgram(troll_program.program);
	glActiveTexture(GL_TEXTURE5);
	glBindTexture(GL_TEXTURE_2D, troll_tex[0]);
	glActiveTexture(GL_TEXTURE6);
	glBindTexture(GL_TEXTURE_2D, troll_tex[1]);
	glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
	glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, 256, 1, GL_RGB,
						GL_UNSIGNED_BYTE, rgb);
	glActiveTexture(GL_TEXTURE7);
	glBindTexture(GL_TEXTURE_2D, troll_tex[2]);
	glActiveTexture(GL_TEXTURE0);
	glUniform1f(uX_location, xpos);
	glUniform2f(uTrollSize_location, window_width, window_height);
	glDisable(GL_BLEND);
	u2gl_draw_triangle_strip(&troll_program, fb_obj, 4);
	glEnable(GL_BLEND);
}

#if 0
static void draw_triangle(float *f, int c)
{
	u2gl_set_color(&triangle_program, color[c]);

	obj[0] = *f++;
	obj[1] = *f++;

	obj[3] = *f++;
	obj[4] = *f++;

	obj[6] = *f++;
	obj[7] = *f++;

	u2gl_draw_triangle_strip(&triangle_program, obj, 3);
}
#endif

void draw_quad(float x1, float y1, float x2, float y2, float x3, float y3, float x4, float y4)
{
	glBindFramebuffer(GL_FRAMEBUFFER, framebuffer);

	glUseProgram(triangle_program.program);
	u2gl_set_color(&triangle_program, color[1]);

	obj[0] = x1;
	obj[1] = 199 - y1;

	obj[3] = x2;
	obj[4] = 199 - y2;

	obj[6] = x4;
	obj[7] = 199 - y4;

	obj[9] = x3;
	obj[10] = 199 - y3;

	u2gl_draw_triangle_strip(&triangle_program, obj, 4);
}

/* A rectangle on the screen in 320x200 coordinates, y down, with VGA
   color components 0-63 and an opacity 0-1 */
void draw_rect(float x1, float y1, float x2, float y2,
					int r, int g, int b, float a)
{
	float c[4] = { r / 63.0f, g / 63.0f, b / 63.0f, a };

	glBindFramebuffer(GL_FRAMEBUFFER, 0);
	glUseProgram(triangle_program.program);
	u2gl_set_color(&triangle_program, c);

	obj[0] = x1; obj[1] = 200 - y1;
	obj[3] = x2; obj[4] = 200 - y1;
	obj[6] = x1; obj[7] = 200 - y2;
	obj[9] = x2; obj[10] = 200 - y2;
	u2gl_draw_triangle_strip(&triangle_program, obj, 4);
}

/* Clear the screen itself (clear_screen clears the framebuffer) */
void clear_display()
{
	glBindFramebuffer(GL_FRAMEBUFFER, 0);
	glClearColor(0, 0, 0, 1);
	glClear(GL_COLOR_BUFFER_BIT);
	glClearColor(0, 0, 0, 0);
}

void draw_palette()
{
	int i;

	glUseProgram(triangle_program.program);
	for (i = 0; i < 256; i++) {
		u2gl_set_color(&triangle_program, color[i]);
	
		obj[0] = 20 + (i - 64 * (i / 64)) * 4;
		obj[1] = 45 -10 * (i / 64) ;
		obj[3] = obj[0];
		obj[4] = obj[1] - 10;
		obj[6] = obj[0] + 4;
		obj[7] = obj[1] - 10;
	
		u2gl_draw_triangle_strip(&triangle_program, obj, 3);
	}
}

#if 0 /* unused: the sr-port.png logo (not in the depot) is never drawn */
static void init_texture()
{
	GLuint tex;
	glGenTextures(1, &tex);
	glBindTexture(GL_TEXTURE_2D, tex);

	u2gl_set_tex_coords(tex_coords);

	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);

	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);

	int width, height;
	unsigned char* image = load_image("sr-port.png", &width, &height);
	glTexImage2D(GL_TEXTURE_2D, 0, GL_RGB, width, height, 0, GL_RGB,
				GL_UNSIGNED_BYTE, image);
	free_image(image);

	glGenerateMipmap(GL_TEXTURE_2D);
	u2gl_check_error("init_texture");
}
#endif

extern int window_width;
extern int window_height;

int init_opengl()
{
	GLuint v, f;
	GLuint fb_texture;

	view_width = 320;
	view_height = 200;

	glActiveTexture(GL_TEXTURE0);

// The framebuffer, which regroups 0, 1, or more textures, and 0 or 1 depth buffer.
glGenFramebuffers(1, &framebuffer);
glBindFramebuffer(GL_FRAMEBUFFER, framebuffer);
// The texture we're going to render to
glGenTextures(1, &fb_texture);
// "Bind" the newly created texture : all future texture functions will modify this texture
glBindTexture(GL_TEXTURE_2D, fb_texture);
u2gl_set_tex_coords(tex_coords);
// Give an empty image to OpenGL ( the last "0" )
glTexImage2D(GL_TEXTURE_2D, 0,GL_RGB, window_width, window_height, 0,GL_RGB, GL_UNSIGNED_BYTE, 0);
// Poor filtering. Needed !
glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
// Set "fb_texture" as our colour attachement #0
glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, fb_texture, 0);
// Set the list of draw buffers.
//GLenum DrawBuffers[1] = {GL_COLOR_ATTACHMENT0};
//glDrawBuffers(1, DrawBuffers); // "1" is the size of DrawBuffers
	u2gl_check_error("framebuffer texture");


	v = u2gl_compile_vertex_shader(vertex_shader);
	f = u2gl_compile_fragment_shader(fragment_shader);
	u2gl_create_program(&triangle_program, f, v);

	f = u2gl_compile_fragment_shader(fragment_shader_doit);
	u2gl_create_program(&doit_program, f, v);

	init_vga();

	v = u2gl_compile_vertex_shader(vertex_shader_texture);
	f = u2gl_compile_fragment_shader(fragment_shader_doitfb);
	u2gl_create_program(&doitfb_program, f, v);

	//doitfb_location = glGetUniformLocation(doitfb_program.program, "uTexture");


	glDisable(GL_DEPTH_TEST);
	glEnable(GL_BLEND);
	//glBlendFunc(GL_SRC_ALPHA, GL_ONE);
	glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

	glClearColor(.0, .0, .0, 0);

	u2gl_check_error("init_opengl");

	u2gl_projection(0, view_width, 0, view_height, &triangle_program);
	u2gl_projection(0, view_width, 0, view_height, &doitfb_program);
	u2gl_projection(0, view_width, 0, view_height, &doit_program);

	return 0;
}

void blend_alpha()
{
	glBlendFunc(GL_SRC_ALPHA, GL_ONE);
}

void blend_color()
{
	glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
}

void clear_screen()
{
	glBindFramebuffer(GL_FRAMEBUFFER, framebuffer);
	glClear(GL_COLOR_BUFFER_BIT);
}
