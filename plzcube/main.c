/*
 * PLZCUBE, the cube with the plasma on its faces: the end of PLZPART.EXE
 * (PLZPART/VECT.C with PLZFILL.C, PLZA.ASM and SPLINE.ASM), drawn with
 * OpenGL at the window's resolution. The original drew it at 320x134 in a
 * tweaked VGA mode; here the path, rotation, face culling and lighting are
 * VECT.C's in floating point, and a fragment shader works out each pixel
 * the way PLZA.ASM's polygon filler did: the texture coordinates walked
 * down the face's edges and across each line (so the faces warp as they
 * did), the texture the plasma PLZFILL.C built, computed from its sines,
 * with DIST1's wobble, through the face's shaded palette. With -v it's
 * drawn as the original did instead, on the VGA (plzvga.c).
 */

#include <stdio.h>
#include <math.h>
#include <SDL.h>
#include "dis.h"
#include "graphics.h"
#include "glplat.h"
#include "u2gl.h"
#include "plzcube.h"

extern int window_width, window_height;

/* PLZFILL.C's palettes: 64 colors for each of the three plasmas */
static unsigned char pal[3][64][3];

static void init_palettes(void)
{
	int a;

	for (a = 1; a < 32; a++) {		/* must-sini-valk */
		pal[0][a][0] = 0;
		pal[0][a][1] = 0;
		pal[0][a][2] = a * 2;
	}
	for (a = 0; a < 32; a++) {
		pal[0][a + 32][0] = a * 2;
		pal[0][a + 32][1] = a * 2;
		pal[0][a + 32][2] = 63;
	}
	for (a = 0; a < 32; a++) {		/* must-pun-kelt */
		pal[1][a][0] = a * 2;
		pal[1][a][1] = 0;
		pal[1][a][2] = 0;
	}
	for (a = 0; a < 32; a++) {
		pal[1][a + 32][0] = 63;
		pal[1][a + 32][1] = a * 2;
		pal[1][a + 32][2] = 0;
	}
	for (a = 0; a < 32; a++) {		/* must-orans-viol */
		pal[2][a][0] = a;
		pal[2][a][1] = 0;
		pal[2][a][2] = a * 2 / 3;
	}
	for (a = 0; a < 32; a++) {
		pal[2][a + 32][0] = 31 - a;
		pal[2][a + 32][1] = a * 2;
		pal[2][a + 32][2] = 21;
	}
}

/*
 * The shaders. Positions are in the original's screen: x 0-320, y in its
 * 134 lines, each 3 of the VGA's 400 scan lines.
 *
 * PLZA.ASM filled a face a line at a time from its top corner, with the
 * texture coordinates stepped down the left and right edges and then
 * across the line, so the fragment shader finds where its line crosses
 * the face's edges and does the same. The texture (PLZFILL.C's kuva) is
 * sini[(y * 4 + sini[x * 2]) & 511] / 4 + 32, sini being 127 sin over 512,
 * a color 0-63 in the face's palette; DIST1 moves each texture line along
 * by sini[(dd + y) * 8] / 3, dd going round 64 with the frames.
 */
static const char vertex_shader[] =
"attribute vec4 aPosition;\n"
"varying vec2 vXY;\n"
"\n"
"void main() {\n"
"    vXY = aPosition.xy;\n"
"    gl_Position = vec4(aPosition.x / 160.0 - 1.0,\n"
"                       1.0 - aPosition.y * 3.0 / 200.0, 0.0, 1.0);\n"
"}\n";

static const char fragment_shader[] =
"precision highp float;\n"
"uniform vec2 uP[4];\n"		/* the face's corners on screen */
"uniform vec2 uT[4];\n"		/* and in the texture */
"uniform float uDD;\n"		/* DIST1's row */
"uniform float uRow;\n"		/* the face's palette in uPal */
"uniform sampler2D uPal;\n"
"varying vec2 vXY;\n"
"\n"
"const float PI = 3.14159265358979;\n"
"\n"
"/* where line y crosses the edge a-b, if it does: the leftmost and\n"
"   rightmost crossings and the texture there */\n"
"void edge(vec2 a, vec2 b, vec2 ta, vec2 tb, float y,\n"
"          inout float xl, inout vec2 tl, inout float xr, inout vec2 tr) {\n"
"    if (a.y == b.y || y < min(a.y, b.y) || y > max(a.y, b.y))\n"
"        return;\n"
"    float t = (y - a.y) / (b.y - a.y);\n"
"    float x = mix(a.x, b.x, t);\n"
"    vec2 tc = mix(ta, tb, t);\n"
"    if (x < xl) { xl = x; tl = tc; }\n"
"    if (x > xr) { xr = x; tr = tc; }\n"
"}\n"
"\n"
"void main() {\n"
"    float xl = 1e9, xr = -1e9;\n"
"    vec2 tl = uT[0], tr = uT[0];\n"
"    edge(uP[0], uP[1], uT[0], uT[1], vXY.y, xl, tl, xr, tr);\n"
"    edge(uP[1], uP[2], uT[1], uT[2], vXY.y, xl, tl, xr, tr);\n"
"    edge(uP[2], uP[3], uT[2], uT[3], vXY.y, xl, tl, xr, tr);\n"
"    edge(uP[3], uP[0], uT[3], uT[0], vXY.y, xl, tl, xr, tr);\n"
"    float s = xr > xl ? clamp((vXY.x - xl) / (xr - xl), 0.0, 1.0) : 0.0;\n"
"    vec2 t = mix(tl, tr, s);\n"
"    float x = t.x + 127.0 / 3.0 * sin((uDD + t.y) * PI / 32.0);\n"
"    float c = 127.0 / 4.0 * sin((t.y * 4.0 + 127.0 * sin(x * PI / 128.0))\n"
"                                * PI / 256.0) + 32.0;\n"
"    gl_FragColor = texture2D(uPal, vec2((c + 0.5) / 64.0, uRow));\n"
"}\n";

static struct u2gl_program prog;
static GLint uP_location, uT_location, uDD_location, uRow_location;
static GLint uPal_location;
static GLuint pal_tex;
static unsigned char pal_rgb[4][64][3];	/* the shaded palettes, 8 bits */

static void init_opengl(void)
{
	u2gl_create_program(&prog,
		u2gl_compile_fragment_shader(fragment_shader),
		u2gl_compile_vertex_shader(vertex_shader));
	uP_location = glGetUniformLocation(prog.program, "uP");
	uT_location = glGetUniformLocation(prog.program, "uT");
	uDD_location = glGetUniformLocation(prog.program, "uDD");
	uRow_location = glGetUniformLocation(prog.program, "uRow");
	uPal_location = glGetUniformLocation(prog.program, "uPal");

	/* the three palettes a row each, smoothly between the colors */
	glGenTextures(1, &pal_tex);
	glActiveTexture(GL_TEXTURE0);
	glBindTexture(GL_TEXTURE_2D, pal_tex);
	glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
	glTexImage2D(GL_TEXTURE_2D, 0, GL_RGB, 64, 4, 0, GL_RGB,
						GL_UNSIGNED_BYTE, pal_rgb);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
}

/* VECT.C */
static const struct { int x, y, z; } pnt0[8] = {
	{ 125, 125, 125 }, { 125, -125, 125 }, { -125, -125, 125 },
	{ -125, 125, 125 }, { 125, 125, -125 }, { 125, -125, -125 },
	{ -125, -125, -125 }, { -125, 125, -125 }
};
static struct { float xx, yy, zz, x, y; } point[8];
static const struct { int p1, p2, p3, p4, color; } pg[6] = {
	{ 1, 2, 3, 0, 0 }, { 7, 6, 5, 4, 0 }, { 0, 4, 5, 1, 1 },
	{ 1, 5, 6, 2, 2 }, { 2, 6, 7, 3, 1 }, { 3, 7, 4, 0, 2 }
};
static int ptodraw[6];
static float shade[6];
static int polys;

static float tx, ty, dis, kx, ky, kz, ls_kx, ls_ky;
static float ls_x, ls_y, ls_z;
static float m[3][3];			/* the rotation */

/* SPLINE.ASM: the path's 8 values at position (256 a point) */
static void getspl(int where, float *v)
{
	const short *p = rata + (where >> 8) * 8;
	const short *c = splinecoef + (where & 255);
	int i;

	for (i = 0; i < 8; i++)
		v[i] = (p[3 * 8 + i] * c[0] + p[2 * 8 + i] * c[256] +
			p[1 * 8 + i] * c[512] + p[0 * 8 + i] * c[768]) /
								32768.0f;
}

/* ...between the positions */
static void getspl_smooth(float where)
{
	int w = (int)where, i;
	float f = where - w, a[8], b[8];

	getspl(w, a);
	getspl(w + 1, b);
	for (i = 0; i < 8; i++)
		a[i] += (b[i] - a[i]) * f;
	tx = a[0]; ty = a[1]; dis = a[2];
	kx = a[3]; ky = a[4]; kz = a[5];
	ls_kx = a[6]; ls_ky = a[7];
}

/* count_const: the angles go round in 1024 (sinit, kosinit) */
static void count_const(void)
{
	const float k = 2 * M_PI / 1024;
	float sx = sinf(kx * k), cx = cosf(kx * k);
	float sy = sinf(ky * k), cy = cosf(ky * k);
	float sz = sinf(kz * k), cz = cosf(kz * k);

	m[0][0] = cy * cz;
	m[0][1] = cy * sz;
	m[0][2] = -sy;
	m[1][0] = sx * cz * sy - cx * sz;
	m[1][1] = sx * sy * sz + cx * cz;
	m[1][2] = cy * sx;
	m[2][0] = cx * cz * sy + sx * sz;
	m[2][1] = cx * sy * sz - sx * cz;
	m[2][2] = cy * cx;
}

static void rotate(void)
{
	int a;

	for (a = 0; a < 8; a++) {
		float x = pnt0[a].x, y = pnt0[a].y, z = pnt0[a].z;
		float xx = x * m[0][0] + y * m[0][1] + z * m[0][2] + tx;
		float yy = x * m[1][0] + y * m[1][1] + z * m[1][2] + ty;
		float zz = x * m[2][0] + y * m[2][1] + z * m[2][2] + dis;

		point[a].xx = xx;
		point[a].yy = yy;
		point[a].zz = zz;
		/* (drawn 160 on in the 640 wide page, shown from 160) */
		point[a].x = xx * 256 / zz + 160;
		point[a].y = yy * 142 / zz + 66;
	}
}

/* the faces turned towards the viewer, lit by the light source */
static void sort_faces(void)
{
	int a, p = 0;

	for (a = 0; a < 6; a++) {
		float x = point[pg[a].p1].xx;
		float y = point[pg[a].p1].yy;
		float z = point[pg[a].p1].zz;
		float ax = point[pg[a].p2].xx - x;
		float ay = point[pg[a].p2].yy - y;
		float az = point[pg[a].p2].zz - z;
		float bx = point[pg[a].p3].xx - x;
		float by = point[pg[a].p3].yy - y;
		float bz = point[pg[a].p3].zz - z;
		float nx = ay * bz - az * by;
		float ny = az * bx - ax * bz;
		float nz = ax * by - ay * bx;	/* normal */

		if (-x * nx - y * ny - z * nz > 0)	/* view vector . normal */
			continue;
		shade[p] = (ls_x * nx + ls_y * ny + ls_z * nz) / 250000 + 32;
		ptodraw[p++] = a;
	}
	polys = p;
}

static void calculate(float frames)
{
	const float k = 2 * M_PI / 1024;

	getspl_smooth(4 * 256 + frames * 4);
	ls_y = 128 * cosf(ls_kx * k);
	ls_x = 128 * sinf(ls_kx * k) * sinf(ls_ky * k);
	ls_z = 128 * sinf(ls_kx * k) * cosf(ls_ky * k);
	count_const();
	rotate();
	sort_faces();
}

/* PLZA.ASM shadepal: a face's 64 colors at shade/64 (the VGA's 6 bit
   components to 8) */
static void shadepal(int color, float s)
{
	int a, c;

	if (s < 0)
		s = 0;
	for (a = 0; a < 64; a++)
		for (c = 0; c < 3; c++) {
			float v = pal[color][a][c] * s / 64 * 255 / 63;

			pal_rgb[color][a][c] = v > 255 ? 255 : (unsigned char)v;
		}
}

static void clear(void)
{
	glBindFramebuffer(GL_FRAMEBUFFER, 0);
	glViewport(0, 0, window_width, window_height);
	glClearColor(0, 0, 0, 1);
	glClear(GL_COLOR_BUFFER_BIT);
}

static void draw(float frames)
{
	/* PLZFILL.C's do_poly: the texture's corners */
	static const float txt[8] = { 64, 4,  190, 4,  190, 60,  64, 60 };
	int a, i;

	clear();
	glDisable(GL_BLEND);
	glDisable(GL_DEPTH_TEST);
	glDisable(GL_CULL_FACE);
	glUseProgram(prog.program);

	for (a = 0; a < polys; a++)
		shadepal(pg[ptodraw[a]].color, shade[a]);
	glActiveTexture(GL_TEXTURE0);
	glBindTexture(GL_TEXTURE_2D, pal_tex);
	glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
	glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, 64, 4, GL_RGB,
						GL_UNSIGNED_BYTE, pal_rgb);
	glUniform1i(uPal_location, 0);
	glUniform2fv(uT_location, 4, txt);
	/* dd = ((frames & 63) + 1) & 63, and DIST1 repeats every 64 rows */
	glUniform1f(uDD_location, fmodf(frames, 64) + 1);

	for (a = 0; a < polys; a++) {
		int f = ptodraw[a];
		const int pi[4] = { pg[f].p1, pg[f].p2, pg[f].p3, pg[f].p4 };
		float p[8], obj[12];

		for (i = 0; i < 4; i++) {
			p[i * 2] = obj[i * 3] = point[pi[i]].x;
			p[i * 2 + 1] = obj[i * 3 + 1] = point[pi[i]].y;
			obj[i * 3 + 2] = 0;
		}
		glUniform2fv(uP_location, 4, p);
		glUniform1f(uRow_location, (pg[f].color + 0.5f) / 4);
		u2gl_draw_triangle_fan(&prog, obj, 4);
	}
}

int main(int argc, char **argv)
{
	Uint64 start;
	float frames;
	int a;

	if (init_graphics("Plzcube", argc, argv) < 0) {
		fprintf(stderr, "Can't init graphics\n");
		return 1;
	}
	dis_partstart();
	/* in the demo, after the plasma */
	dis_music(1, 68, 0);

	if (vga_look()) {
		plzcube_vga();
		return 0;
	}

	init_palettes();
	init_opengl();

	while (dis_musplus() < 13 && !dis_exit()) {
		clear();
		swap_buffers();
	}

	/* the frames, 70 a second, from here; drawn as often as the display
	   shows them, the path in between the frames */
	start = demo_clock();
	while (!dis_exit()) {
		a = dis_musplus();
		if (a >= -4 && a < 0)
			break;
		frames = (float)((double)(demo_clock() - start) * 70 /
							demo_clock_freq());
		calculate(frames);
		draw(frames);
		swap_buffers();
	}
	return 0;
}
