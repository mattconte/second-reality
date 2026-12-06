/*
 * MNTSCRL drawn with OpenGL at the window's resolution, from the VGA's
 * DAC and main.c's place in the text:
 *
 * The hill picture upscaled with xBR (common/xbr.c), its choices on the
 * picture's own palette.
 *
 * The text through a map from the screen to the text (font columns and
 * rows), fitted to the three position tables: each table puts every text
 * pixel on a few screen pixels, a third of the band's in stripes, the
 * three a third of a text pixel apart along the text (table k shows font
 * column c where the map says c - k/3), so the VGA showed the text
 * interlaced, a third of it updated each frame. Here the map is a weighted
 * affine fit around each screen pixel (the tables' rounding averaged out;
 * common/scrollmap.c), filled in behind the leaves, and the text is drawn
 * from it everywhere at once, a third of a text pixel on each frame. The text strip itself is
 * upscaled with xBR once, into a texture.
 *
 * As on the VGA, a text level t (1-7) over a sky pixel l (0-31) shows
 * color 128 + l + t, levels in between blended; the leaves (32 and up)
 * hide the text.
 */

#include <stdlib.h>
#include <string.h>
#include <math.h>
#include "glplat.h"
#include "u2gl.h"
#include "xbr.h"
#include "scrollmap.h"
#include "mntscrl.h"

extern int window_width, window_height;

#define W	320
#define H	200
#define TW	640		/* the text strip */
#define TH	31
#define FONTW	237
#define UP	8		/* the strip's upscale */

static const char vertex_shader[] =
"attribute vec4 aPosition;\n"
"\n"
"void main() {\n"
"    gl_Position = vec4(aPosition.xy, 0.0, 1.0);\n"
"}\n";

/* The text strip upscaled UP times: its levels (0-7) as grays */
static const char strip_head[] =
"precision highp float;\n"
"uniform sampler2D uStrip;\n"
"\n"
"float xbr_index(vec2 p) {\n"
"    p = clamp(p, vec2(0.0), vec2(639.0, 30.0));\n"
"    return floor(texture2D(uStrip, (p + 0.5) / vec2(640.0, 31.0)).r\n"
"                 * 255.0 + 0.5);\n"
"}\n"
"\n"
"vec3 xbr_color(float l) {\n"
"    return vec3(l / 7.0);\n"
"}\n"
"\n"
"vec3 xbr_pic(float l) {\n"
"    return vec3(l / 7.0);\n"
"}\n"
"\n";

static const char strip_main[] =
"void main() {\n"
"    gl_FragColor = vec4(xbr(gl_FragCoord.xy / 8.0), 1.0);\n"
"}\n";

/* The screen, 320x200 (y down) */
static const char screen_head[] =
"precision highp float;\n"
"uniform sampler2D uHill;\n"
"uniform sampler2D uPal;\n"
"uniform sampler2D uPicPal;\n"
"uniform sampler2D uMap;\n"
"uniform sampler2D uText;\n"
"uniform vec2 uSize;\n"
"uniform float uS;\n"
"uniform float uOn;\n"
"float t;\n"			/* the text's level here */
"\n"
"float xbr_index(vec2 p) {\n"
"    p = clamp(p, vec2(0.0), vec2(319.0, 199.0));\n"
"    return floor(texture2D(uHill, (p + 0.5) / vec2(320.0, 200.0)).r\n"
"                 * 255.0 + 0.5);\n"
"}\n"
"\n"
"vec3 dac(float c) {\n"
"    return texture2D(uPal, vec2((c + 0.5) / 256.0, 0.5)).rgb;\n"
"}\n"
"\n"
"vec3 xbr_color(float l) {\n"
"    if (t <= 0.0 || l >= 32.0)\n"
"        return dac(l);\n"
"    if (t < 1.0)\n"
"        return mix(dac(l), dac(129.0 + l), t);\n"
"    float f = min(floor(t), 6.0);\n"
"    return mix(dac(128.0 + l + f), dac(129.0 + l + f), t - f);\n"
"}\n"
"\n"
"vec3 xbr_pic(float l) {\n"
"    return texture2D(uPicPal, vec2((l + 0.5) / 256.0, 0.5)).rgb;\n"
"}\n"
"\n";

static const char screen_main[] =
"void main() {\n"
"    vec2 s = vec2(gl_FragCoord.x, uSize.y - gl_FragCoord.y)\n"
"             * vec2(320.0, 200.0) / uSize;\n"
"    vec4 m = texture2D(uMap, s / vec2(320.0, 200.0));\n"
"    t = 0.0;\n"
"    if (uOn > 0.0 && m.b > 0.5) {\n"
"        float c = m.r * 65535.0 / 64.0 - 256.0 + 0.5 - 104.0 + uS;\n"
"        float v = m.g * 65535.0 / 64.0 - 256.0 + 0.5;\n"
"        if (c >= 0.0 && v >= 0.0 && v < 31.0)\n"
"            t = texture2D(uText, vec2(min(c, 639.9) / 640.0,\n"
"                                      v / 31.0)).r * 7.0;\n"
"    }\n"
"    gl_FragColor = vec4(xbr(s), 1.0);\n"
"}\n";

static struct u2gl_program prog;
static GLuint tex[5];		/* hill, DAC, its palette, map, text */
static GLint uSize_location, uS_location, uOn_location;

/* The text strip (640x31 levels) upscaled with xBR into tex[4] */
static void upscale_strip(const unsigned char *text)
{
	static const float quad[12] = {
		-1, -1, 0,   1, -1, 0,   -1, 1, 0,   1, 1, 0
	};
	struct u2gl_program sp;
	GLuint strip, fb;
	GLint oldfb;

	memset(&sp, 0, sizeof sp);
	u2gl_create_program(&sp, xbr_fragment_shader(strip_head, strip_main),
				u2gl_compile_vertex_shader(vertex_shader));
	glUseProgram(sp.program);
	glUniform1i(glGetUniformLocation(sp.program, "uStrip"), 1);

	glGenTextures(1, &strip);
	glActiveTexture(GL_TEXTURE1);
	glBindTexture(GL_TEXTURE_2D, strip);
	glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
	glTexImage2D(GL_TEXTURE_2D, 0, GL_LUMINANCE, TW, TH, 0, GL_LUMINANCE,
						GL_UNSIGNED_BYTE, text);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);

	glActiveTexture(GL_TEXTURE5);
	glBindTexture(GL_TEXTURE_2D, tex[4]);
	glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, TW * UP, TH * UP, 0, GL_RGBA,
						GL_UNSIGNED_BYTE, NULL);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);

	glGetIntegerv(GL_FRAMEBUFFER_BINDING, &oldfb);
	glGenFramebuffers(1, &fb);
	glBindFramebuffer(GL_FRAMEBUFFER, fb);
	glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0,
					GL_TEXTURE_2D, tex[4], 0);
	glViewport(0, 0, TW * UP, TH * UP);
	glDisable(GL_BLEND);
	glActiveTexture(GL_TEXTURE1);
	glBindTexture(GL_TEXTURE_2D, strip);
	glActiveTexture(GL_TEXTURE0);
	u2gl_draw_triangle_strip(&sp, (float *)quad, 4);

	glBindFramebuffer(GL_FRAMEBUFFER, oldfb);
	glDeleteFramebuffers(1, &fb);
	glDeleteTextures(1, &strip);
	glDeleteProgram(sp.program);
	glViewport(0, 0, window_width, window_height);
}

/* hill: 320x200 indices; pal: its palette (6 bit components); text: the
   strip, 640x31 levels 0-7; pos: the three tables */
void mntscrl_gl_init(const unsigned char *hill, const unsigned char *pal,
			const unsigned char *text,
			const unsigned char *const pos[3], const size_t size[3])
{
	static unsigned short map[W * H * 4];
	static unsigned char leaves[W * H];
	unsigned char rgb[768];
	int i;

	for (i = 0; i < 768; i++)
		rgb[i] = (pal[i] & 63) * 255 / 63;
	for (i = 0; i < W * H; i++)
		leaves[i] = hill[i] >= 32;
	scroll_map(map, pos, size, FONTW, TH, leaves, 2, 0);

	if (!prog.program) {
		u2gl_create_program(&prog,
			xbr_fragment_shader(screen_head, screen_main),
			u2gl_compile_vertex_shader(vertex_shader));
		glUseProgram(prog.program);
		glUniform1i(glGetUniformLocation(prog.program, "uHill"), 1);
		glUniform1i(glGetUniformLocation(prog.program, "uPal"), 2);
		glUniform1i(glGetUniformLocation(prog.program, "uPicPal"), 3);
		glUniform1i(glGetUniformLocation(prog.program, "uMap"), 4);
		glUniform1i(glGetUniformLocation(prog.program, "uText"), 5);
		uSize_location = glGetUniformLocation(prog.program, "uSize");
		uS_location = glGetUniformLocation(prog.program, "uS");
		uOn_location = glGetUniformLocation(prog.program, "uOn");
		glGenTextures(5, tex);
	}

	glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
	for (i = 0; i < 4; i++) {
		GLint filter = i == 3 ? GL_LINEAR : GL_NEAREST;

		glActiveTexture(GL_TEXTURE1 + i);
		glBindTexture(GL_TEXTURE_2D, tex[i]);
		if (i == 0)
			glTexImage2D(GL_TEXTURE_2D, 0, GL_LUMINANCE, W, H, 0,
				GL_LUMINANCE, GL_UNSIGNED_BYTE, hill);
		else if (i == 3)
			glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA16, W, H, 0,
				GL_RGBA, GL_UNSIGNED_SHORT, map);
		else
			glTexImage2D(GL_TEXTURE_2D, 0, GL_RGB, 256, 1, 0,
				GL_RGB, GL_UNSIGNED_BYTE, i == 2 ? rgb : NULL);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, filter);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, filter);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
	}
	upscale_strip(text);
	glActiveTexture(GL_TEXTURE0);
}

/* dac: the VGA's; s: the font's place (columns scrolled, in thirds);
   on: the text is up */
void mntscrl_gl_draw(const unsigned char *dac, float s, int on)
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
	for (i = 0; i < 5; i++) {
		glActiveTexture(GL_TEXTURE1 + i);
		glBindTexture(GL_TEXTURE_2D, tex[i]);
	}
	glActiveTexture(GL_TEXTURE2);
	glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
	glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, 256, 1, GL_RGB,
						GL_UNSIGNED_BYTE, rgb);
	glActiveTexture(GL_TEXTURE0);
	glUniform2f(uSize_location, window_width, window_height);
	glUniform1f(uS_location, s);
	glUniform1f(uOn_location, on);
	u2gl_draw_triangle_strip(&prog, (float *)quad, 4);
}
