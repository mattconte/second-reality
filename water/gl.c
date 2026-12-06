/*
 * RAYSCRL drawn with OpenGL at the window's resolution, from the VGA's
 * DAC and main.c's place in the text:
 *
 * The picture (the spheres) upscaled with xBR (common/xbr.c), its choices
 * on the palette's own colors.
 *
 * The sword over it through a map from the screen to the text, fitted to
 * the three position tables (common/scrollmap.c; the separate pictures of
 * it, through the water and in the spheres, fitted apart): the VGA showed
 * it interlaced, a third of the pixels updated each frame from tables a
 * third of a text pixel apart; here it's drawn everywhere at once, a third
 * of a text pixel on each frame, upscaled with xBR where it's magnified,
 * the picture showing where it's clear (color 0), its edges blended.
 */

#include "glplat.h"
#include "u2gl.h"
#include "xbr.h"
#include "scrollmap.h"
#include "rayscrl.h"

extern int window_width, window_height;

#define W	320
#define H	200
#define FBUFW	158		/* the text the tables draw */
#define FBUFH	34
#define FONTW	400		/* MIEKKA.SCI */
#define FONTH	34

static const char vertex_shader[] =
"attribute vec4 aPosition;\n"
"\n"
"void main() {\n"
"    gl_Position = vec4(aPosition.xy, 0.0, 1.0);\n"
"}\n";

/*
 * The screen is 320x200 (y down). The text's place: column c of what the
 * tables draw (fbuf) is the font's column c + uPlace - 159 (the newest
 * column comes in at the right, 157, a frame after main.c puts it in),
 * nothing before the font's start, its column 390 after its end
 */
static const char head[] =
"precision highp float;\n"
"uniform sampler2D uPic;\n"
"uniform sampler2D uPal;\n"
"uniform sampler2D uPicPal;\n"
"uniform sampler2D uMap;\n"
"uniform sampler2D uFont;\n"
"uniform vec2 uSize;\n"
"uniform float uPlace;\n"
"vec3 bg;\n"			/* the picture here, upscaled */
"\n"
"vec3 dac(float c) {\n"
"    return texture2D(uPal, vec2((c + 0.5) / 256.0, 0.5)).rgb;\n"
"}\n"
"\n"
"vec3 own(float c) {\n"
"    return texture2D(uPicPal, vec2((c + 0.5) / 256.0, 0.5)).rgb;\n"
"}\n"
"\n"
"float xbr_index(vec2 p) {\n"
"    p = clamp(p, vec2(0.0), vec2(319.0, 199.0));\n"
"    return floor(texture2D(uPic, (p + 0.5) / vec2(320.0, 200.0)).r\n"
"                 * 255.0 + 0.5);\n"
"}\n"
"\n"
"vec3 xbr_color(float l) {\n"
"    return dac(l);\n"
"}\n"
"\n"
"vec3 xbr_pic(float l) {\n"
"    return own(l);\n"
"}\n"
"\n"
"float txt_index(vec2 p) {\n"
"    if (p.x < 0.0 || p.y < 0.0 || p.y >= 34.0)\n"
"        return 0.0;\n"
"    p.x = min(p.x, 390.0);\n"
"    return floor(texture2D(uFont, (p + 0.5) / vec2(400.0, 34.0)).r\n"
"                 * 255.0 + 0.5);\n"
"}\n"
"\n"
"vec3 txt_color(float l) {\n"
"    return l == 0.0 ? bg : dac(l);\n"
"}\n"
"\n"
"vec3 txt_pic(float l) {\n"
"    return own(l);\n"
"}\n"
"\n";

static const char main_[] =
"void main() {\n"
"    vec2 s = vec2(gl_FragCoord.x, uSize.y - gl_FragCoord.y)\n"
"             * vec2(320.0, 200.0) / uSize;\n"
"    vec4 m = texture2D(uMap, s / vec2(320.0, 200.0));\n"
"    bg = xbr(s);\n"
"    if (m.b > 0.5) {\n"
"        vec2 q = vec2(m.r, m.g) * 65535.0 / 64.0 - 256.0;\n"
"        bg = txt(vec2(q.x + uPlace - 159.0 + 0.5, q.y + 0.5));\n"
"    }\n"
"    gl_FragColor = vec4(bg, 1.0);\n"
"}\n";

static struct u2gl_program prog;
static GLuint tex[5];		/* picture, DAC, palette, map, font */
static GLint uSize_location, uPlace_location;

/* pic: 320x200 indices; pal: the palette (6 bit components); font: 400x34
   indices; pos: the three tables */
void rayscrl_gl_init(const unsigned char *pic, const unsigned char *pal,
			const unsigned char *font,
			const unsigned char *const pos[3], const size_t size[3])
{
	static unsigned short map[W * H * 4];
	unsigned char rgb[768];
	int i;

	for (i = 0; i < 768; i++)
		rgb[i] = (pal[i] & 63) * 255 / 63;
	scroll_map(map, pos, size, FBUFW, FBUFH, NULL, 1, 1);

	if (!prog.program) {
		u2gl_create_program(&prog,
			xbr_fragment_shader2(head, "txt", main_),
			u2gl_compile_vertex_shader(vertex_shader));
		glUseProgram(prog.program);
		glUniform1i(glGetUniformLocation(prog.program, "uPic"), 1);
		glUniform1i(glGetUniformLocation(prog.program, "uPal"), 2);
		glUniform1i(glGetUniformLocation(prog.program, "uPicPal"), 3);
		glUniform1i(glGetUniformLocation(prog.program, "uMap"), 4);
		glUniform1i(glGetUniformLocation(prog.program, "uFont"), 5);
		uSize_location = glGetUniformLocation(prog.program, "uSize");
		uPlace_location = glGetUniformLocation(prog.program, "uPlace");
		glGenTextures(5, tex);
	}

	glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
	for (i = 0; i < 5; i++) {
		GLint filter = i == 3 ? GL_LINEAR : GL_NEAREST;

		glActiveTexture(GL_TEXTURE1 + i);
		glBindTexture(GL_TEXTURE_2D, tex[i]);
		if (i == 0)
			glTexImage2D(GL_TEXTURE_2D, 0, GL_LUMINANCE, W, H, 0,
				GL_LUMINANCE, GL_UNSIGNED_BYTE, pic);
		else if (i == 3)
			glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA16, W, H, 0,
				GL_RGBA, GL_UNSIGNED_SHORT, map);
		else if (i == 4)
			glTexImage2D(GL_TEXTURE_2D, 0, GL_LUMINANCE, FONTW,
				FONTH, 0, GL_LUMINANCE, GL_UNSIGNED_BYTE, font);
		else
			glTexImage2D(GL_TEXTURE_2D, 0, GL_RGB, 256, 1, 0,
				GL_RGB, GL_UNSIGNED_BYTE, i == 2 ? rgb : NULL);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, filter);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, filter);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
	}
	glActiveTexture(GL_TEXTURE0);
}

/* dac: the VGA's; place: columns scrolled, in thirds (the table) */
void rayscrl_gl_draw(const unsigned char *dac, float place)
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
	glUniform1f(uPlace_location, place);
	u2gl_draw_triangle_strip(&prog, (float *)quad, 4);
}
