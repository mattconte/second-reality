/*
 * ALKU drawn with OpenGL at the window's resolution, from the VGA's state
 * (main.c's present): the landscape from its picture, scrolled smoothly
 * between the original's whole pixels and upscaled with xBR (Hyllian's
 * xBR-lv2); the text from the screen, its 2 bit levels filtered so the
 * letters' edges are smooth; the colors through the DAC, which the fades
 * program. On the VGA a pixel was the landscape's color (0-63) plus 64
 * times the text's level over it (0-3): the shader does the same with the
 * levels in between. xBR (common/xbr.c) decides where the edges are on the
 * picture's own colors, so they hold still while the palette fades; the
 * colors it blends along them are the DAC's.
 */

#include <stdio.h>
#include "glplat.h"
#include "u2gl.h"
#include "xbr.h"
#include "alku.h"

extern int window_width, window_height;

static const char vertex_shader[] =
"attribute vec4 aPosition;\n"
"\n"
"void main() {\n"
"    gl_Position = vec4(aPosition.xy, 0.0, 1.0);\n"
"}\n";

/* the screen is 320x400 (y down); the landscape's 150 rows are on scan
   lines 50-349, each on two, uScroll pixels on */
static const char fragment_head[] =
"precision highp float;\n"
"uniform sampler2D uLand;\n"
"uniform sampler2D uText;\n"
"uniform sampler2D uPal;\n"
"uniform sampler2D uPicPal;\n"
"uniform vec2 uSize;\n"
"uniform float uScroll;\n"
"float t;\n"			/* the text's level over the pixel */
"\n"
"float xbr_index(vec2 p) {\n"
"    if (p.y < 0.0 || p.y >= 150.0)\n"
"        return 0.0;\n"
"    return floor(texture2D(uLand, (p + 0.5) / vec2(640.0, 150.0)).r\n"
"                 * 255.0 + 0.5);\n"
"}\n"
"\n"
"/* landscape color l with text level t (0-3, smooth) over it */\n"
"vec3 xbr_color(float l) {\n"
"    float c = min(floor(t), 2.0);\n"
"    vec3 a = texture2D(uPal, vec2((l + 64.0 * c + 0.5) / 256.0, 0.5)).rgb;\n"
"    vec3 b = texture2D(uPal, vec2((l + 64.0 * c + 64.5) / 256.0, 0.5)).rgb;\n"
"    return mix(a, b, t - c);\n"
"}\n"
"\n"
"/* the picture's own color for l */\n"
"vec3 xbr_pic(float l) {\n"
"    return texture2D(uPicPal, vec2((l + 0.5) / 64.0, 0.5)).rgb;\n"
"}\n"
"\n";

static const char fragment_main[] =
"void main() {\n"
"    vec2 s = vec2(gl_FragCoord.x, uSize.y - gl_FragCoord.y)\n"
"             * vec2(320.0, 400.0) / uSize;\n"
"    t = texture2D(uText, s / vec2(320.0, 400.0)).r * 255.0 / 85.0;\n"
"    gl_FragColor = vec4(xbr(vec2(s.x + uScroll, (s.y - 50.0) / 2.0)), 1.0);\n"
"}\n";

static struct u2gl_program prog;
static GLuint tex[4];		/* landscape, text, palette, picture's */
static GLint uSize_location, uScroll_location;

/* the landscape: 640x150, a byte a pixel, 640 bytes a row; its palette,
   64 colors of 6 bit components */
void alku_gl_init(const unsigned char *land, const unsigned char *pal)
{
	static const GLint filter[4] = {
		GL_NEAREST, GL_LINEAR, GL_NEAREST, GL_NEAREST
	};
	unsigned char rgb[64 * 3];
	int i;

	for (i = 0; i < 64 * 3; i++)
		rgb[i] = (pal[i] & 63) * 255 / 63;

	u2gl_create_program(&prog,
		xbr_fragment_shader(fragment_head, fragment_main),
		u2gl_compile_vertex_shader(vertex_shader));
	glUseProgram(prog.program);
	glUniform1i(glGetUniformLocation(prog.program, "uLand"), 1);
	glUniform1i(glGetUniformLocation(prog.program, "uText"), 2);
	glUniform1i(glGetUniformLocation(prog.program, "uPal"), 3);
	glUniform1i(glGetUniformLocation(prog.program, "uPicPal"), 4);
	uSize_location = glGetUniformLocation(prog.program, "uSize");
	uScroll_location = glGetUniformLocation(prog.program, "uScroll");

	glGenTextures(4, tex);
	glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
	for (i = 0; i < 4; i++) {
		glActiveTexture(GL_TEXTURE1 + i);
		glBindTexture(GL_TEXTURE_2D, tex[i]);
		if (i == 0)
			glTexImage2D(GL_TEXTURE_2D, 0, GL_LUMINANCE, 640, 150,
				0, GL_LUMINANCE, GL_UNSIGNED_BYTE, land);
		else if (i == 1)
			glTexImage2D(GL_TEXTURE_2D, 0, GL_LUMINANCE, 320, 400,
				0, GL_LUMINANCE, GL_UNSIGNED_BYTE, NULL);
		else if (i == 2)
			glTexImage2D(GL_TEXTURE_2D, 0, GL_RGB, 256, 1, 0,
					GL_RGB, GL_UNSIGNED_BYTE, NULL);
		else
			glTexImage2D(GL_TEXTURE_2D, 0, GL_RGB, 64, 1, 0,
					GL_RGB, GL_UNSIGNED_BYTE, rgb);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, filter[i]);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, filter[i]);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S,
							GL_CLAMP_TO_EDGE);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T,
							GL_CLAMP_TO_EDGE);
	}
	glActiveTexture(GL_TEXTURE0);
}

/* text: 320x400 levels 0-3 (as 0, 85, 170, 255); dac: the VGA's 256
   colors, 6 bits a component; scroll: the landscape's left edge */
void alku_gl_draw(const unsigned char *text, const unsigned char *dac,
								float scroll)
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
	glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
	glActiveTexture(GL_TEXTURE1);
	glBindTexture(GL_TEXTURE_2D, tex[0]);
	glActiveTexture(GL_TEXTURE2);
	glBindTexture(GL_TEXTURE_2D, tex[1]);
	glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, 320, 400, GL_LUMINANCE,
						GL_UNSIGNED_BYTE, text);
	glActiveTexture(GL_TEXTURE3);
	glBindTexture(GL_TEXTURE_2D, tex[2]);
	glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, 256, 1, GL_RGB,
						GL_UNSIGNED_BYTE, rgb);
	glActiveTexture(GL_TEXTURE4);
	glBindTexture(GL_TEXTURE_2D, tex[3]);
	glActiveTexture(GL_TEXTURE0);
	glUniform2f(uSize_location, window_width, window_height);
	glUniform1f(uScroll_location, scroll);
	u2gl_draw_triangle_strip(&prog, (float *)quad, 4);
}
