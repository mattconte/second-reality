/*
 * ENDSCRL drawn with OpenGL at the window's resolution, from the VGA's DAC
 * and main.c's scan lines: the text upscaled with xBR (common/xbr.c),
 * scrolled smoothly instead of a scan line every other retrace.
 *
 * The screen is 640x400, the newest scan line at the bottom. main.c hands
 * over each scan line it makes (640 colors, 0-3: the font's levels, which
 * the attribute controller passes to DAC colors 0-3 as they are), kept in
 * a ring of 512; the screen shows the 400 before a place that main.c moves
 * on half a scan line a retrace, a scan line behind the VGA so the newest
 * comes in whole. Black (color 0) before the first.
 */

#include "glplat.h"
#include "u2gl.h"
#include "xbr.h"
#include "endscrl.h"

extern int window_width, window_height;

#define W	640
#define RING	512

static const char vertex_shader[] =
"attribute vec4 aPosition;\n"
"\n"
"void main() {\n"
"    gl_Position = vec4(aPosition.xy, 0.0, 1.0);\n"
"}\n";

static const char head[] =
"precision highp float;\n"
"uniform sampler2D uLines;\n"
"uniform sampler2D uPal;\n"
"uniform vec2 uSize;\n"
"uniform float uPlace;\n"
"uniform float uNewest;\n"
"\n"
"float xbr_index(vec2 p) {\n"
"    if (p.x < 0.0 || p.x >= 640.0 || p.y < 0.0 || p.y > uNewest)\n"
"        return 0.0;\n"
"    return floor(texture2D(uLines, vec2((p.x + 0.5) / 640.0,\n"
"                 (mod(p.y, 512.0) + 0.5) / 512.0)).r * 255.0 + 0.5);\n"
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
"             * vec2(640.0, 400.0) / uSize;\n"
"    gl_FragColor = vec4(xbr(vec2(s.x, s.y + uPlace - 400.0)), 1.0);\n"
"}\n";

static struct u2gl_program prog;
static GLuint tex[2];		/* the scan lines, the DAC */
static GLint uSize_location, uPlace_location, uNewest_location;
static int newest = -1;

void endscrl_gl_init(void)
{
	static unsigned char black[W * RING];
	int i;

	if (!prog.program) {
		u2gl_create_program(&prog, xbr_fragment_shader(head, main_),
				u2gl_compile_vertex_shader(vertex_shader));
		glUseProgram(prog.program);
		glUniform1i(glGetUniformLocation(prog.program, "uLines"), 1);
		glUniform1i(glGetUniformLocation(prog.program, "uPal"), 2);
		uSize_location = glGetUniformLocation(prog.program, "uSize");
		uPlace_location = glGetUniformLocation(prog.program, "uPlace");
		uNewest_location = glGetUniformLocation(prog.program, "uNewest");
		glGenTextures(2, tex);
	}
	newest = -1;
	glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
	for (i = 0; i < 2; i++) {
		glActiveTexture(GL_TEXTURE1 + i);
		glBindTexture(GL_TEXTURE_2D, tex[i]);
		if (i == 0)
			glTexImage2D(GL_TEXTURE_2D, 0, GL_LUMINANCE, W, RING, 0,
				GL_LUMINANCE, GL_UNSIGNED_BYTE, black);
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

/* Scan line n (0 the first) of the scroll: 640 colors */
void endscrl_gl_line(int n, const unsigned char *line)
{
	glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
	glActiveTexture(GL_TEXTURE1);
	glBindTexture(GL_TEXTURE_2D, tex[0]);
	glTexSubImage2D(GL_TEXTURE_2D, 0, 0, n % RING, W, 1, GL_LUMINANCE,
						GL_UNSIGNED_BYTE, line);
	glActiveTexture(GL_TEXTURE0);
	newest = n;
}

/* dac: the VGA's; place: the screen's bottom, in scan lines */
void endscrl_gl_draw(const unsigned char *dac, float place)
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
	glUniform1f(uPlace_location, place);
	glUniform1f(uNewest_location, newest);
	u2gl_draw_triangle_strip(&prog, (float *)quad, 4);
}
