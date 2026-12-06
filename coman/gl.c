/*
 * 3DSINFLD drawn with OpenGL at the window's resolution: THELOOP.INC's ray
 * cast for each pixel of the window instead of each of 160 columns.
 *
 * A column's ray steps out over the field (W1 along x plus W2 along y,
 * words of the wave tables); step k is D_k out (the steps before it, 1
 * each, 2 from step 64) and reads the waves D_k + its own step out, adding
 * its bxadd. The ray of row R (0 the bottom) is D_k * (s0 + R * ds) - k
 * high there: s0 is the -6 + 0xec00/65536 the loop starts ecx with, ds the
 * 0x0a00/65536 it adds to it a row, and each step's adc ax,0ffffh takes 1
 * off. The row shows the first step whose field is above its ray, in color
 * ((height + lea) & 0xff) / 2. Here the column, the row and the waves
 * between their words are continuous, and the colors blend along the
 * palette (colors 0-127, a ramp).
 *
 * The screen as docopy left it: rows 140 and up of the columns (and above
 * them) black, row R on screen row 209 + rise - R, columns 2 pixels wide.
 */

#include "glplat.h"
#include "u2gl.h"
#include "coman.h"

extern int window_width, window_height;

static const char vertex_shader[] =
"attribute vec4 aPosition;\n"
"\n"
"void main() {\n"
"    gl_Position = vec4(aPosition.xy, 0.0, 1.0);\n"
"}\n";

static const char fragment_shader[] =
"precision highp float;\n"
"uniform sampler2D uW1;\n"
"uniform sampler2D uW2;\n"
"uniform sampler2D uPal;\n"
"uniform vec4 uStep[128];\n"	/* position, distance, bxadd, lea */
"uniform vec2 uSize;\n"
"uniform vec2 uStart;\n"		/* xw, yw */
"uniform vec4 uRot;\n"		/* rcos, rsin, rcos2, rsin2 */
"uniform float uRise;\n"
"\n"
"float word(sampler2D t, float i) {\n"
"    i = mod(i, 32768.0);\n"
"    return texture2D(t, vec2((mod(i, 256.0) + 0.5) / 256.0,\n"
"                             (floor(i / 256.0) + 0.5) / 128.0)).r\n"
"           * 65535.0 - 32768.0;\n"
"}\n"
"\n"
	/* at byte offset b, between the words */
"float wave(sampler2D t, float b) {\n"
"    float i = b / 2.0, i0 = floor(i);\n"
"    return mix(word(t, i0), word(t, i0 + 1.0), i - i0);\n"
"}\n"
"\n"
"vec3 dac(float c) {\n"
"    return texture2D(uPal, vec2((c + 0.5) / 256.0, 0.5)).rgb;\n"
"}\n"
"\n"
"void main() {\n"
"    vec2 s = vec2(gl_FragCoord.x, uSize.y - gl_FragCoord.y)\n"
"             * vec2(320.0, 200.0) / uSize;\n"
"    float r = 209.0 + uRise - s.y + 0.5;\n"
"    gl_FragColor = vec4(0.0, 0.0, 0.0, 1.0);\n"
"    if (r >= 140.0)\n"
"        return;\n"
"    float x = s.x / 2.0 - 0.5 - 80.0;\n"
"    float xa = (x * uRot.x + 160.0 * uRot.y) / 256.0;\n"
"    float ya = (160.0 * uRot.z - x * uRot.w) / 256.0;\n"
"    float slope = -6.0 + 60416.0 / 65536.0 + r * 2560.0 / 65536.0;\n"
"    for (int k = 0; k < 128; k++) {\n"
"        vec4 t = uStep[k];\n"
"        float h = wave(uW1, uStart.x + t.x * xa) +\n"
"                  wave(uW2, uStart.y + t.x * ya) + t.z;\n"
"        if (h > t.y * slope - float(k)) {\n"
"            float c = mod(h + t.w, 256.0) / 2.0, c0 = floor(c);\n"
"            gl_FragColor = vec4(mix(dac(c0), dac(min(c0 + 1.0, 127.0)),\n"
"                                    c - c0), 1.0);\n"
"            return;\n"
"        }\n"
"    }\n"
"}\n";

static struct u2gl_program prog;
static GLuint tex[3];		/* W1, W2, the DAC */
static GLint uSize_location, uStart_location, uRot_location;
static GLint uRise_location;

/* w1, w2: the wave tables, 32768 little endian words */
void coman_gl_init(const unsigned char *w1, const unsigned char *w2)
{
	static unsigned short words[32768];
	float steps[128 * 4];
	int i, k, d;

	if (!prog.program) {
		u2gl_create_program(&prog,
			u2gl_compile_fragment_shader(fragment_shader),
			u2gl_compile_vertex_shader(vertex_shader));
		glUseProgram(prog.program);
		glUniform1i(glGetUniformLocation(prog.program, "uW1"), 1);
		glUniform1i(glGetUniformLocation(prog.program, "uW2"), 2);
		glUniform1i(glGetUniformLocation(prog.program, "uPal"), 3);
		uSize_location = glGetUniformLocation(prog.program, "uSize");
		uStart_location = glGetUniformLocation(prog.program, "uStart");
		uRot_location = glGetUniformLocation(prog.program, "uRot");
		uRise_location = glGetUniformLocation(prog.program, "uRise");
		glGenTextures(3, tex);
	}
	glUseProgram(prog.program);
	for (k = d = 0; k < THELOOP_STEPS; k++) {
		const struct theloop_step *t = &theloop_steps[k];

		steps[k * 4 + 0] = d + t->sina;
		steps[k * 4 + 1] = d;
		steps[k * 4 + 2] = t->bxadd;
		steps[k * 4 + 3] = t->lea;
		d += t->sina;
	}
	glUniform4fv(glGetUniformLocation(prog.program, "uStep"), 128, steps);

	glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
	for (i = 0; i < 3; i++) {
		glActiveTexture(GL_TEXTURE1 + i);
		glBindTexture(GL_TEXTURE_2D, tex[i]);
		if (i < 2) {
			const unsigned char *w = i ? w2 : w1;

			for (k = 0; k < 32768; k++)
				words[k] = (unsigned short)((short)(w[k * 2] |
						w[k * 2 + 1] << 8) + 32768);
			glTexImage2D(GL_TEXTURE_2D, 0, GL_LUMINANCE16, 256, 128,
				0, GL_LUMINANCE, GL_UNSIGNED_SHORT, words);
		} else
			glTexImage2D(GL_TEXTURE_2D, 0, GL_RGB, 256, 1, 0,
					GL_RGB, GL_UNSIGNED_BYTE, NULL);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
	}
	glActiveTexture(GL_TEXTURE0);
}

/* The frame: the waves' start (xw, yw), the rotation (rcos, rsin, rcos2,
   rsin2, sin1024 units) and the rise, through the DAC */
void coman_gl_draw(const unsigned char *dac, const int *view, int rise)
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
	glUniform2f(uStart_location, view[0], view[1]);
	glUniform4f(uRot_location, view[2], view[3], view[4], view[5]);
	glUniform1f(uRise_location, rise);
	u2gl_draw_triangle_strip(&prog, (float *)quad, 4);
}
