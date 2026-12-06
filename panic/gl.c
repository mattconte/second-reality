/*
 * The troll squashing to a line (main.c's shutdown loop) drawn at the
 * window's resolution: the whole picture (320x400) squeezed into the band
 * the original drew, upscaled with xBR (common/xbr.c) as TECHNO draws it,
 * where the VGA had a row of it for each of its own; the colors through
 * the DAC, which the loop fades towards white, xBR's choices on the
 * picture's own palette. Black above and below.
 */

#include "glplat.h"
#include "u2gl.h"
#include "xbr.h"
#include "panic.h"

extern int window_width, window_height;

static const char vertex_shader[] =
"attribute vec4 aPosition;\n"
"\n"
"void main() {\n"
"    gl_Position = vec4(aPosition.xy, 0.0, 1.0);\n"
"}\n";

/* the screen is 320x400 scan lines (y down); the band from uTop, uHeight
   scan lines high, black above and below (index -1) */
static const char fragment_head[] =
"precision highp float;\n"
"uniform sampler2D uPic;\n"
"uniform sampler2D uPal;\n"
"uniform sampler2D uPicPal;\n"
"uniform vec2 uSize;\n"
"uniform float uTop;\n"
"uniform float uHeight;\n"
"\n"
"float xbr_index(vec2 p) {\n"
"    if (p.y < 0.0 || p.y >= 400.0)\n"
"        return -1.0;\n"
"    p.x = clamp(p.x, 0.0, 319.0);\n"
"    return floor(texture2D(uPic, (p + 0.5) / vec2(320.0, 400.0)).r\n"
"                 * 255.0 + 0.5);\n"
"}\n"
"\n"
"vec3 xbr_color(float l) {\n"
"    if (l < 0.0)\n"
"        return vec3(0.0);\n"
"    return texture2D(uPal, vec2((l + 0.5) / 256.0, 0.5)).rgb;\n"
"}\n"
"\n"
"vec3 xbr_pic(float l) {\n"
"    if (l < 0.0)\n"
"        return vec3(0.0);\n"
"    return texture2D(uPicPal, vec2((l + 0.5) / 256.0, 0.5)).rgb;\n"
"}\n"
"\n";

static const char fragment_main[] =
"void main() {\n"
"    vec2 s = vec2(gl_FragCoord.x, uSize.y - gl_FragCoord.y)\n"
"             * vec2(320.0, 400.0) / uSize;\n"
"    float y = (s.y - uTop) / uHeight * 400.0;\n"
"    if (y < -3.0 || y >= 403.0) {\n"
"        gl_FragColor = vec4(0.0, 0.0, 0.0, 1.0);\n"
"        return;\n"
"    }\n"
"    gl_FragColor = vec4(xbr(vec2(s.x, y)), 1.0);\n"
"}\n";

static struct u2gl_program prog;
static GLuint tex[3];		/* the picture, the DAC, the picture's palette */
static GLint uSize_location, uTop_location, uHeight_location;

/* pic: 320x400 color indices; pal: its 256 colors, 6 bit components */
void panic_gl_init(const unsigned char *pic, const unsigned char *pal)
{
	unsigned char rgb[768];
	int i;

	for (i = 0; i < 768; i++)
		rgb[i] = (pal[i] & 63) * 255 / 63;

	if (!prog.program) {
		u2gl_create_program(&prog,
			xbr_fragment_shader(fragment_head, fragment_main),
			u2gl_compile_vertex_shader(vertex_shader));
		glUseProgram(prog.program);
		glUniform1i(glGetUniformLocation(prog.program, "uPic"), 1);
		glUniform1i(glGetUniformLocation(prog.program, "uPal"), 2);
		glUniform1i(glGetUniformLocation(prog.program, "uPicPal"), 3);
		uSize_location = glGetUniformLocation(prog.program, "uSize");
		uTop_location = glGetUniformLocation(prog.program, "uTop");
		uHeight_location = glGetUniformLocation(prog.program,
								"uHeight");
		glGenTextures(3, tex);
	}
	glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
	for (i = 0; i < 3; i++) {
		glActiveTexture(GL_TEXTURE1 + i);
		glBindTexture(GL_TEXTURE_2D, tex[i]);
		if (i == 0)
			glTexImage2D(GL_TEXTURE_2D, 0, GL_LUMINANCE, 320, 400,
				0, GL_LUMINANCE, GL_UNSIGNED_BYTE, pic);
		else
			glTexImage2D(GL_TEXTURE_2D, 0, GL_RGB, 256, 1, 0,
				GL_RGB, GL_UNSIGNED_BYTE, i == 2 ? rgb : NULL);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
	}
	glActiveTexture(GL_TEXTURE0);
}

/* the band from scan line top, height scan lines high; dac: the VGA's */
void panic_gl_band(const unsigned char *dac, float top, float height)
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
	glBindTexture(GL_TEXTURE_2D, tex[0]);
	glActiveTexture(GL_TEXTURE2);
	glBindTexture(GL_TEXTURE_2D, tex[1]);
	glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
	glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, 256, 1, GL_RGB,
						GL_UNSIGNED_BYTE, rgb);
	glActiveTexture(GL_TEXTURE3);
	glBindTexture(GL_TEXTURE_2D, tex[2]);
	glActiveTexture(GL_TEXTURE0);
	glUniform2f(uSize_location, window_width, window_height);
	glUniform1f(uTop_location, top);
	glUniform1f(uHeight_location, height);
	u2gl_draw_triangle_strip(&prog, (float *)quad, 4);
}
