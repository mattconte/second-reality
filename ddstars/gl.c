/*
 * DDSTARS drawn with OpenGL at the window's resolution, from the VGA's DAC
 * and main.c's stars and texts.
 *
 * The ring of 64 star buffers (320x100, never cleared: the trails) is 64
 * textures at 4 times the resolution; each star main.c adds is a round dot
 * there at its place before rounding, in its color's bits: bit 0 in red,
 * bit 1 in green, added and clamped, so overlapping dots OR as the planes
 * did. The screen (320x200 here) shows a buffer on the top half and one
 * mirrored on the bottom half, each pixel through the DAC (colors 0-3),
 * filtered between the buffer's pixels.
 *
 * The rising text, 320 pixels wide, its rows from the text picture
 * (TEXTS.16, colors 4-7), upscaled with xBR (common/xbr.c): the VGA showed
 * text row j on the odd line of screen row 151 - ax + j, for j up to
 * ax - 5, the stars on the even lines; here it covers the row, the brighter
 * of the two showing.
 */

#include "glplat.h"
#include "u2gl.h"
#include "xbr.h"
#include "ddstars.h"

extern int window_width, window_height;

#define BUFS	64
#define SCALE	4
#define BW	(320 * SCALE)
#define BH	(100 * SCALE)

static const char quad_vertex_shader[] =
"attribute vec4 aPosition;\n"
"\n"
"void main() {\n"
"    gl_Position = vec4(aPosition.xy, 0.0, 1.0);\n"
"}\n";

static const char dot_vertex_shader[] =
"attribute vec4 aDot;\n"		/* x, y (buffer pixels), corner */
"attribute vec2 aBits;\n"
"varying vec2 vCorner;\n"
"varying vec2 vBits;\n"
"\n"
"void main() {\n"
"    vCorner = aDot.zw;\n"
"    vBits = aBits;\n"
"    vec2 p = aDot.xy + aDot.zw * 0.5;\n"
"    gl_Position = vec4(p.x / 160.0 - 1.0, p.y / 50.0 - 1.0, 0.0, 1.0);\n"
"}\n";

static const char dot_fragment_shader[] =
"precision highp float;\n"
"varying vec2 vCorner;\n"
"varying vec2 vBits;\n"
"\n"
"void main() {\n"
"    if (length(vCorner) > 0.9)\n"	/* (0.45 pixels across) */
"        discard;\n"
"    gl_FragColor = vec4(vBits, 0.0, 1.0);\n"
"}\n";

static const char head[] =
"precision highp float;\n"
"uniform sampler2D uTop;\n"
"uniform sampler2D uBottom;\n"
"uniform sampler2D uText;\n"
"uniform sampler2D uPal;\n"
"uniform vec2 uSize;\n"
"uniform float uRow;\n"		/* the text's first row in the picture */
"uniform float uAx;\n"
"uniform float uStars;\n"		/* 0: no buffers shown yet */
"\n"
"vec3 dac(float l) {\n"
"    return texture2D(uPal, vec2((l + 0.5) / 256.0, 0.5)).rgb;\n"
"}\n"
"\n"
"vec3 star(sampler2D t, vec2 q) {\n"
"    vec4 b = texture2D(t, q / vec2(1280.0, 400.0));\n"
"    return dac(floor(b.r + 0.5) + 2.0 * floor(b.g + 0.5));\n"
"}\n"
"\n"
	/* at p (buffer pixels, 320x100), filtered */
"vec3 stars(sampler2D t, vec2 p) {\n"
"    vec2 q = p * 4.0 - 0.5, f = fract(q), q0 = floor(q) + 0.5;\n"
"    return mix(mix(star(t, q0), star(t, q0 + vec2(1.0, 0.0)), f.x),\n"
"               mix(star(t, q0 + vec2(0.0, 1.0)), star(t, q0 + 1.0), f.x),\n"
"               f.y);\n"
"}\n"
"\n"
"float xbr_index(vec2 p) {\n"
"    if (p.x < 0.0 || p.x >= 320.0 || p.y < 0.0 || p.y >= uAx - 4.0)\n"
"        return 0.0;\n"
"    return floor(texture2D(uText, vec2((p.x + 0.5) / 320.0,\n"
"                 (uRow + p.y + 0.5) / 200.0)).r * 255.0 + 0.5);\n"
"}\n"
"\n"
"vec3 xbr_color(float l) {\n"
"    return dac(4.0 + l);\n"
"}\n"
"\n"
"vec3 xbr_pic(float l) {\n"
"    return xbr_color(l);\n"
"}\n"
"\n";

static const char main_[] =
"void main() {\n"
"    vec2 s = vec2(gl_FragCoord.x, uSize.y - gl_FragCoord.y)\n"
"             * vec2(320.0, 200.0) / uSize;\n"
"    vec3 c = vec3(0.0);\n"
"    if (uStars > 0.5)\n"
"        c = s.y < 100.0 ? stars(uTop, s) :\n"
"                          stars(uBottom, vec2(s.x, 200.0 - s.y));\n"
"    c = max(c, xbr(vec2(s.x, s.y - 151.0 + uAx)));\n"
"    gl_FragColor = vec4(c, 1.0);\n"
"}\n";

static struct u2gl_program prog, dot;
static GLuint tex[BUFS], fbo[BUFS], text_tex, pal_tex;
static GLint uSize_location, uRow_location, uAx_location, uStars_location;
static GLint aDot_location, aBits_location;

/* text: TEXTS.16's 200 rows of 320 colors (0-3) */
void ddstars_gl_init(const unsigned char *text)
{
	int i;

	if (!prog.program) {
		u2gl_create_program(&prog, xbr_fragment_shader(head, main_),
			u2gl_compile_vertex_shader(quad_vertex_shader));
		glUseProgram(prog.program);
		glUniform1i(glGetUniformLocation(prog.program, "uTop"), 1);
		glUniform1i(glGetUniformLocation(prog.program, "uBottom"), 2);
		glUniform1i(glGetUniformLocation(prog.program, "uText"), 3);
		glUniform1i(glGetUniformLocation(prog.program, "uPal"), 4);
		uSize_location = glGetUniformLocation(prog.program, "uSize");
		uRow_location = glGetUniformLocation(prog.program, "uRow");
		uAx_location = glGetUniformLocation(prog.program, "uAx");
		uStars_location = glGetUniformLocation(prog.program, "uStars");

		u2gl_create_program(&dot,
			u2gl_compile_fragment_shader(dot_fragment_shader),
			u2gl_compile_vertex_shader(dot_vertex_shader));
		aDot_location = glGetAttribLocation(dot.program, "aDot");
		aBits_location = glGetAttribLocation(dot.program, "aBits");

		glGenTextures(BUFS, tex);
		glGenFramebuffers(BUFS, fbo);
		glGenTextures(1, &text_tex);
		glGenTextures(1, &pal_tex);
	}

	glActiveTexture(GL_TEXTURE1);
	for (i = 0; i < BUFS; i++) {
		glBindTexture(GL_TEXTURE_2D, tex[i]);
		glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, BW, BH, 0, GL_RGBA,
						GL_UNSIGNED_BYTE, NULL);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
		glBindFramebuffer(GL_FRAMEBUFFER, fbo[i]);
		glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0,
					GL_TEXTURE_2D, tex[i], 0);
		glClearColor(0, 0, 0, 1);
		glClear(GL_COLOR_BUFFER_BIT);
	}
	glBindFramebuffer(GL_FRAMEBUFFER, 0);

	glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
	glActiveTexture(GL_TEXTURE3);
	glBindTexture(GL_TEXTURE_2D, text_tex);
	glTexImage2D(GL_TEXTURE_2D, 0, GL_LUMINANCE, 320, 200, 0,
				GL_LUMINANCE, GL_UNSIGNED_BYTE, text);
	glActiveTexture(GL_TEXTURE4);
	glBindTexture(GL_TEXTURE_2D, pal_tex);
	glTexImage2D(GL_TEXTURE_2D, 0, GL_RGB, 256, 1, 0, GL_RGB,
						GL_UNSIGNED_BYTE, NULL);
	for (i = 3; i <= 4; i++) {
		glActiveTexture(GL_TEXTURE0 + i);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
	}
	glActiveTexture(GL_TEXTURE0);
}

/* n stars (x, y in pixels of the buffer, color 1-3) into buffer e, and
   buffer f too if it's not -1 */
void ddstars_gl_stars(int e, int f, const float *s, int n)
{
	static float dots[2048 * 6 * 4], bits[2048 * 6 * 2];
	static const float corner[6][2] = {
		{ -1, -1 }, { 1, -1 }, { -1, 1 }, { -1, 1 }, { 1, -1 }, { 1, 1 }
	};
	int i, k, b;

	if (n > 2048)
		n = 2048;
	for (i = 0; i < n; i++) {
		int c = (int)s[i * 3 + 2];

		for (k = 0; k < 6; k++) {
			float *d = &dots[(i * 6 + k) * 4];

			d[0] = s[i * 3 + 0];
			d[1] = s[i * 3 + 1];
			d[2] = corner[k][0];
			d[3] = corner[k][1];
			bits[(i * 6 + k) * 2 + 0] = c & 1;
			bits[(i * 6 + k) * 2 + 1] = c >> 1 & 1;
		}
	}
	glUseProgram(dot.program);
	glEnable(GL_BLEND);
	glBlendFunc(GL_ONE, GL_ONE);
	glViewport(0, 0, BW, BH);
	glEnableVertexAttribArray(aDot_location);
	glEnableVertexAttribArray(aBits_location);
	glVertexAttribPointer(aDot_location, 4, GL_FLOAT, GL_FALSE, 0, dots);
	glVertexAttribPointer(aBits_location, 2, GL_FLOAT, GL_FALSE, 0, bits);
	for (b = 0; b < 2; b++) {
		int t = b ? f : e;

		if (t < 0 || !n)
			continue;
		glBindFramebuffer(GL_FRAMEBUFFER, fbo[t]);
		glDrawArrays(GL_TRIANGLES, 0, n * 6);
	}
	glDisableVertexAttribArray(aDot_location);
	glDisableVertexAttribArray(aBits_location);
	glDisable(GL_BLEND);
	glBindFramebuffer(GL_FRAMEBUFFER, 0);
}

/* dac: the VGA's; top, bottom: the buffers shown (-1: none yet); row: the
   text's first row in the picture; ax: risetext's (rows ax - 4 shown) */
void ddstars_gl_draw(const unsigned char *dac, int top, int bottom, int row,
								int ax)
{
	static const float quad[12] = {
		-1, -1, 0,   1, -1, 0,   -1, 1, 0,   1, 1, 0
	};
	unsigned char rgb[768];
	int i;

	for (i = 0; i < 768; i++)
		rgb[i] = (dac[i] & 63) * 255 / 63;
	glBindFramebuffer(GL_FRAMEBUFFER, 0);
	glViewport(0, 0, window_width, window_height);
	glDisable(GL_BLEND);
	glUseProgram(prog.program);
	glActiveTexture(GL_TEXTURE1);
	glBindTexture(GL_TEXTURE_2D, tex[top < 0 ? 0 : top]);
	glActiveTexture(GL_TEXTURE2);
	glBindTexture(GL_TEXTURE_2D, tex[bottom < 0 ? 0 : bottom]);
	glActiveTexture(GL_TEXTURE3);
	glBindTexture(GL_TEXTURE_2D, text_tex);
	glActiveTexture(GL_TEXTURE4);
	glBindTexture(GL_TEXTURE_2D, pal_tex);
	glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
	glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, 256, 1, GL_RGB,
						GL_UNSIGNED_BYTE, rgb);
	glActiveTexture(GL_TEXTURE0);
	glUniform2f(uSize_location, window_width, window_height);
	glUniform1f(uRow_location, row);
	glUniform1f(uAx_location, ax);
	glUniform1f(uStars_location, top >= 0);
	u2gl_draw_triangle_strip(&prog, (float *)quad, 4);
}
