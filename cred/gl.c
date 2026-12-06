/*
 * CRED drawn with OpenGL at the window's resolution, from the VGA's DAC
 * and main.c's split and pan: the picture and the credits, each upscaled
 * with xBR (common/xbr.c).
 *
 * The screen is 320x200. Above the split (in scan lines, 2 a row) the
 * picture, 160x100, panned: screen column x shows the picture's column
 * x + pan - 400. Under it the credits from their top, as MAIN.C drew
 * them (320 wide, the font 32 rows high): the VGA showed every other row
 * of them, a row of the screen for 2 of theirs; here all of them, at the
 * window's resolution. Black (color 0) around both. The split and the
 * pan are continuous.
 */

#include "glplat.h"
#include "u2gl.h"
#include "xbr.h"
#include "cred.h"

extern int window_width, window_height;

static const char vertex_shader[] =
"attribute vec4 aPosition;\n"
"\n"
"void main() {\n"
"    gl_Position = vec4(aPosition.xy, 0.0, 1.0);\n"
"}\n";

static const char head[] =
"precision highp float;\n"
"uniform sampler2D uPic;\n"
"uniform sampler2D uText;\n"
"uniform sampler2D uPal;\n"
"uniform vec2 uSize;\n"
"uniform float uSplit;\n"
"uniform float uPan;\n"
"\n"
"float index(sampler2D t, vec2 p, vec2 size) {\n"
"    if (p.x < 0.0 || p.y < 0.0 || p.x >= size.x || p.y >= size.y)\n"
"        return 0.0;\n"
"    return floor(texture2D(t, (p + 0.5) / size).r * 255.0 + 0.5);\n"
"}\n"
"\n"
"vec3 dac(float l) {\n"
"    return texture2D(uPal, vec2((l + 0.5) / 256.0, 0.5)).rgb;\n"
"}\n"
"\n"
"float xbr_index(vec2 p) { return index(uPic, p, vec2(160.0, 100.0)); }\n"
"vec3 xbr_color(float l) { return dac(l); }\n"
"vec3 xbr_pic(float l) { return dac(l); }\n"
"float txt_index(vec2 p) { return index(uText, p, vec2(320.0, 200.0)); }\n"
"vec3 txt_color(float l) { return dac(l); }\n"
"vec3 txt_pic(float l) { return dac(l); }\n"
"\n";

static const char main_[] =
"void main() {\n"
"    vec2 s = vec2(gl_FragCoord.x, uSize.y - gl_FragCoord.y)\n"
"             * vec2(320.0, 200.0) / uSize;\n"
"    vec3 c;\n"
"    if (s.y * 2.0 < uSplit)\n"
"        c = xbr(vec2(s.x + uPan - 400.0, s.y));\n"
"    else\n"
"        c = txt(vec2(s.x, (s.y - uSplit / 2.0) * 2.0));\n"
"    gl_FragColor = vec4(c, 1.0);\n"
"}\n";

static struct u2gl_program prog;
static GLuint tex[3];		/* picture, credits, DAC */
static GLint uSize_location, uSplit_location, uPan_location;

void cred_gl_init(void)
{
	int i;

	if (!prog.program) {
		u2gl_create_program(&prog,
			xbr_fragment_shader2(head, "txt", main_),
			u2gl_compile_vertex_shader(vertex_shader));
		glUseProgram(prog.program);
		glUniform1i(glGetUniformLocation(prog.program, "uPic"), 1);
		glUniform1i(glGetUniformLocation(prog.program, "uText"), 2);
		glUniform1i(glGetUniformLocation(prog.program, "uPal"), 3);
		uSize_location = glGetUniformLocation(prog.program, "uSize");
		uSplit_location = glGetUniformLocation(prog.program, "uSplit");
		uPan_location = glGetUniformLocation(prog.program, "uPan");
		glGenTextures(3, tex);
	}
	glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
	for (i = 0; i < 3; i++) {
		glActiveTexture(GL_TEXTURE1 + i);
		glBindTexture(GL_TEXTURE_2D, tex[i]);
		if (i == 0)
			glTexImage2D(GL_TEXTURE_2D, 0, GL_LUMINANCE, 160, 100,
				0, GL_LUMINANCE, GL_UNSIGNED_BYTE, NULL);
		else if (i == 1)
			glTexImage2D(GL_TEXTURE_2D, 0, GL_LUMINANCE, 320, 200,
				0, GL_LUMINANCE, GL_UNSIGNED_BYTE, NULL);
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

/* pic: 160x100 indices (as shown); text: the credits, 320x200 indices */
void cred_gl_screen(const unsigned char *pic, const unsigned char *text)
{
	glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
	glActiveTexture(GL_TEXTURE1);
	glBindTexture(GL_TEXTURE_2D, tex[0]);
	glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, 160, 100, GL_LUMINANCE,
						GL_UNSIGNED_BYTE, pic);
	glActiveTexture(GL_TEXTURE2);
	glBindTexture(GL_TEXTURE_2D, tex[1]);
	glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, 320, 200, GL_LUMINANCE,
						GL_UNSIGNED_BYTE, text);
	glActiveTexture(GL_TEXTURE0);
}

/* dac: the VGA's; split: in scan lines (400 the screen); pan: the
   picture's place */
void cred_gl_draw(const unsigned char *dac, float split, float pan)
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
	for (i = 0; i < 3; i++) {
		glActiveTexture(GL_TEXTURE1 + i);
		glBindTexture(GL_TEXTURE_2D, tex[i]);
	}
	glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
	glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, 256, 1, GL_RGB,
						GL_UNSIGNED_BYTE, rgb);
	glActiveTexture(GL_TEXTURE0);
	glUniform2f(uSize_location, window_width, window_height);
	glUniform1f(uSplit_location, split);
	glUniform1f(uPan_location, pan);
	u2gl_draw_triangle_strip(&prog, (float *)quad, 4);
}
