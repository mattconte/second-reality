/*
 * JPLOGO drawn with OpenGL at the window's resolution, from the VGA's DAC
 * and main.c's jelly: the picture (rowdata, 185x400) upscaled with xBR
 * (common/xbr.c), each line of it zoomed sideways as linezoom did.
 *
 * The screen is 320x400. The picture's lines are from screen row y1 to y2
 * (its line b on row y1 + b * (y2 - y1) / 400); line b is
 * 184 + sin(b * 32/25 of sin1024's circle) * xsc / 64 pixels wide, 140 to
 * 244, about the screen's centre, and black (color 0) around it. Here the
 * rows, the lines and the widths are continuous.
 */

#include "glplat.h"
#include "u2gl.h"
#include "xbr.h"
#include "jplogo.h"

extern int window_width, window_height;

#define PICW	185
#define PICH	400

static const char vertex_shader[] =
"attribute vec4 aPosition;\n"
"\n"
"void main() {\n"
"    gl_Position = vec4(aPosition.xy, 0.0, 1.0);\n"
"}\n";

static const char head[] =
"precision highp float;\n"
"uniform sampler2D uPic;\n"
"uniform sampler2D uPal;\n"
"uniform vec2 uSize;\n"
"uniform vec3 uJelly;\n"		/* y1, y2, xsc */
"\n"
"float xbr_index(vec2 p) {\n"
"    if (p.x < 0.0 || p.y < 0.0 || p.x >= 185.0 || p.y >= 400.0)\n"
"        return 0.0;\n"
"    return floor(texture2D(uPic, (p + 0.5) / vec2(185.0, 400.0)).r\n"
"                 * 255.0 + 0.5);\n"
"}\n"
"\n"
"vec3 xbr_color(float l) {\n"
"    return texture2D(uPal, vec2((l + 0.5) / 256.0, 0.5)).rgb;\n"
"}\n"
"\n"
"vec3 xbr_pic(float l) {\n"
"    return xbr_color(l);\n"
"}\n"
"\n";

static const char main_[] =
"void main() {\n"
"    vec2 s = vec2(gl_FragCoord.x, uSize.y - gl_FragCoord.y)\n"
"             * vec2(320.0, 400.0) / uSize;\n"
"    float b = (s.y - uJelly.x) * 400.0 / (uJelly.y - uJelly.x);\n"
"    float w = 184.0 + 255.0 * sin(clamp(b, 0.0, 400.0) * 32.0 / 25.0\n"
"                                  * 3.14159265 / 512.0) * uJelly.z / 64.0;\n"
"    w = clamp(w, 140.0, 244.0);\n"
"    float u = (s.x - 160.0 + w / 2.0) * 185.0 / (w + 1.0);\n"
"    gl_FragColor = vec4(xbr(vec2(u, b)), 1.0);\n"
"}\n";

static struct u2gl_program prog;
static GLuint tex[2];		/* picture, DAC */
static GLint uSize_location, uJelly_location;

/* pic: the picture's lines, 185 indices each */
void jplogo_gl_init(const unsigned char (*pic)[186])
{
	static unsigned char p[PICW * PICH];
	int i, y;

	for (y = 0; y < PICH; y++)
		for (i = 0; i < PICW; i++)
			p[y * PICW + i] = pic[y][i];
	if (!prog.program) {
		u2gl_create_program(&prog, xbr_fragment_shader(head, main_),
				u2gl_compile_vertex_shader(vertex_shader));
		glUseProgram(prog.program);
		glUniform1i(glGetUniformLocation(prog.program, "uPic"), 1);
		glUniform1i(glGetUniformLocation(prog.program, "uPal"), 2);
		uSize_location = glGetUniformLocation(prog.program, "uSize");
		uJelly_location = glGetUniformLocation(prog.program, "uJelly");
		glGenTextures(2, tex);
	}
	glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
	for (i = 0; i < 2; i++) {
		glActiveTexture(GL_TEXTURE1 + i);
		glBindTexture(GL_TEXTURE_2D, tex[i]);
		if (i == 0)
			glTexImage2D(GL_TEXTURE_2D, 0, GL_LUMINANCE, PICW, PICH,
				0, GL_LUMINANCE, GL_UNSIGNED_BYTE, p);
		else
			glTexImage2D(GL_TEXTURE_2D, 0, GL_RGB, 256, 1, 0,
					GL_RGB, GL_UNSIGNED_BYTE, NULL);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
	}
	glActiveTexture(GL_TEXTURE0);
}

/* dac: the VGA's; y1, y2: the picture's rows on the 400 row screen; xsc:
   the wobble */
void jplogo_gl_draw(const unsigned char *dac, float y1, float y2, float xsc)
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
	for (i = 0; i < 2; i++) {
		glActiveTexture(GL_TEXTURE1 + i);
		glBindTexture(GL_TEXTURE_2D, tex[i]);
	}
	glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
	glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, 256, 1, GL_RGB,
						GL_UNSIGNED_BYTE, rgb);
	glActiveTexture(GL_TEXTURE0);
	glUniform2f(uSize_location, window_width, window_height);
	glUniform3f(uJelly_location, y1, y2, xsc);
	u2gl_draw_triangle_strip(&prog, (float *)quad, 4);
}
