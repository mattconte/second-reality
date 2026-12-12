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
 * A step's height depends on the column, not the row, and the row it's
 * above the ray of is the ones below the row where D_k * slope - k reaches
 * it (the slope grows a row). So a first pass works out, for each column of
 * the window and each step, that row (hit) and the step's color, into a
 * texture; seven more make hit the highest of the steps up to it (the
 * running maximum, by strides of 1, 2, 4... 64), so a pixel finds its row's
 * first step that's above it, the first whose maximum is, by halving.
 *
 * The screen as docopy left it: rows 140 and up of the columns (and above
 * them) black, row R on screen row 209 + rise - R, columns 2 pixels wide.
 */

#include "glplat.h"
#include "u2gl.h"
#include "coman.h"
#include "graphics.h"


static const char vertex_shader[] =
"attribute vec4 aPosition;\n"
"\n"
"void main() {\n"
"    gl_Position = vec4(aPosition.xy, 0.0, 1.0);\n"
"}\n";

/* The first pass: a pixel for each column (x) and step (y) */
static const char steps_shader[] =
"precision highp float;\n"
"uniform sampler2D uW1;\n"
"uniform sampler2D uW2;\n"
"uniform vec4 uStep[128];\n"	/* position, distance, bxadd, lea */
"uniform vec2 uSize;\n"
"uniform vec2 uStart;\n"		/* xw, yw */
"uniform vec4 uRot;\n"		/* rcos, rsin, rcos2, rsin2 */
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
"\n"
	/* row r's slope is S0 + r * DS; the step is above the ray of the rows
	   below hit: h > D * slope - k (with D 0, all rows or none) */
"void main() {\n"
"    const float S0 = -6.0 + 60416.0 / 65536.0, DS = 2560.0 / 65536.0;\n"
"    float k = floor(gl_FragCoord.y);\n"
"    vec4 t = uStep[int(k)];\n"
"    float x = gl_FragCoord.x * 320.0 / uSize.x / 2.0 - 0.5 - 80.0;\n"
"    float xa = (x * uRot.x + 160.0 * uRot.y) / 256.0;\n"
"    float ya = (160.0 * uRot.z - x * uRot.w) / 256.0;\n"
"    float h = wave(uW1, uStart.x + t.x * xa) +\n"
"              wave(uW2, uStart.y + t.x * ya) + t.z;\n"
"    float hit = t.y > 0.0 ? ((h + k) / t.y - S0) / DS :\n"
"                h > -k ? 1e9 : -1e9;\n"
"    gl_FragColor = vec4(hit, mod(h + t.w, 256.0) / 2.0, 0.0, 1.0);\n"
"}\n";

/* A stride of the running maximum of the steps' hits down each column */
static const char max_shader[] =
"precision highp float;\n"
"uniform sampler2D uSrc;\n"
"uniform float uWidth;\n"
"uniform float uStride;\n"
"\n"
"void main() {\n"
"    float k = floor(gl_FragCoord.y), u = gl_FragCoord.x / uWidth;\n"
"    vec4 t = texture2D(uSrc, vec2(u, (k + 0.5) / 128.0));\n"
"    if (k >= uStride)\n"
"        t.r = max(t.r, texture2D(uSrc,\n"
"                     vec2(u, (k - uStride + 0.5) / 128.0)).r);\n"
"    gl_FragColor = t;\n"
"}\n";

/* Each pixel of the window: its row's first step that's above it */
static const char fragment_shader[] =
"precision highp float;\n"
"uniform sampler2D uSteps;\n"
"uniform sampler2D uPal;\n"
"uniform vec2 uSize;\n"
"uniform float uRise;\n"
"\n"
"vec3 dac(float c) {\n"
"    return texture2D(uPal, vec2((c + 0.5) / 256.0, 0.5)).rgb;\n"
"}\n"
"\n"
"void main() {\n"
"    float r = 209.0 + uRise - (uSize.y - gl_FragCoord.y) * 200.0 / uSize.y\n"
"              + 0.5;\n"
"    gl_FragColor = vec4(0.0, 0.0, 0.0, 1.0);\n"
"    if (r >= 140.0)\n"
"        return;\n"
"    float u = gl_FragCoord.x / uSize.x;\n"
"    if (texture2D(uSteps, vec2(u, 127.5 / 128.0)).r <= r)\n"
"        return;\n"
"    float lo = 0.0, hi = 127.0;\n"	/* the first is in lo..hi */
"    for (int i = 0; i < 7; i++) {\n"
"        float mid = floor((lo + hi) / 2.0);\n"
"        if (texture2D(uSteps, vec2(u, (mid + 0.5) / 128.0)).r > r)\n"
"            hi = mid;\n"
"        else\n"
"            lo = mid + 1.0;\n"
"    }\n"
"    float c = texture2D(uSteps, vec2(u, (hi + 0.5) / 128.0)).g;\n"
"    float c0 = floor(c);\n"
"    gl_FragColor = vec4(mix(dac(c0), dac(min(c0 + 1.0, 127.0)), c - c0),\n"
"                        1.0);\n"
"}\n";

static struct u2gl_program steps_prog, max_prog, prog;
static GLuint tex[5];		/* W1, W2, the DAC, the steps (two) */
static GLuint steps_fb[2];
static int steps_w;		/* the steps textures' width (window_width) */
static GLint uSteps_size_location, uStart_location, uRot_location;
static GLint uSrc_location, uWidth_location, uStride_location;
static GLint uSize_location, uRise_location;

/* w1, w2: the wave tables, 32768 little endian words */
void coman_gl_init(const unsigned char *w1, const unsigned char *w2)
{
	static unsigned short words[32768];
	float steps[128 * 4];
	int i, k, d;

	if (!prog.program) {
		GLuint p;

		u2gl_create_program(&steps_prog,
			u2gl_compile_fragment_shader(steps_shader),
			u2gl_compile_vertex_shader(vertex_shader));
		p = steps_prog.program;
		glUseProgram(p);
		glUniform1i(glGetUniformLocation(p, "uW1"), 1);
		glUniform1i(glGetUniformLocation(p, "uW2"), 2);
		uSteps_size_location = glGetUniformLocation(p, "uSize");
		uStart_location = glGetUniformLocation(p, "uStart");
		uRot_location = glGetUniformLocation(p, "uRot");

		u2gl_create_program(&max_prog,
			u2gl_compile_fragment_shader(max_shader),
			u2gl_compile_vertex_shader(vertex_shader));
		p = max_prog.program;
		uSrc_location = glGetUniformLocation(p, "uSrc");
		uWidth_location = glGetUniformLocation(p, "uWidth");
		uStride_location = glGetUniformLocation(p, "uStride");

		u2gl_create_program(&prog,
			u2gl_compile_fragment_shader(fragment_shader),
			u2gl_compile_vertex_shader(vertex_shader));
		p = prog.program;
		glUseProgram(p);
		glUniform1i(glGetUniformLocation(p, "uPal"), 3);
		uSize_location = glGetUniformLocation(p, "uSize");
		uRise_location = glGetUniformLocation(p, "uRise");
		glGenTextures(5, tex);
		glGenFramebuffers(2, steps_fb);
	}
	glUseProgram(steps_prog.program);
	for (k = d = 0; k < THELOOP_STEPS; k++) {
		const struct theloop_step *t = &theloop_steps[k];

		steps[k * 4 + 0] = d + t->sina;
		steps[k * 4 + 1] = d;
		steps[k * 4 + 2] = t->bxadd;
		steps[k * 4 + 3] = t->lea;
		d += t->sina;
	}
	glUniform4fv(glGetUniformLocation(steps_prog.program, "uStep"), 128,
								steps);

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

/* The steps textures, a float pixel for each column and step, the passes
   going back and forth between them (made again if the size the parts
   render at changed) */
static void steps_textures(void)
{
	int i;

	if (steps_w == window_width)
		return;
	steps_w = window_width;
	for (i = 0; i < 2; i++) {
		glActiveTexture(GL_TEXTURE4 + i);
		glBindTexture(GL_TEXTURE_2D, tex[3 + i]);
		glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA32F_ARB, steps_w, 128, 0,
						GL_RGBA, GL_FLOAT, NULL);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
		glBindFramebuffer(GL_FRAMEBUFFER, steps_fb[i]);
		glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0,
						GL_TEXTURE_2D, tex[3 + i], 0);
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
	int i, n;

	for (i = 0; i < 768; i++)
		rgb[i] = (dac[i] & 63) * 255 / 63;
	glDisable(GL_BLEND);
	for (i = 0; i < 5; i++) {
		glActiveTexture(GL_TEXTURE1 + i);
		glBindTexture(GL_TEXTURE_2D, tex[i]);
	}

	/* the columns' steps, into the first steps texture (unit 4) */
	steps_textures();
	glBindFramebuffer(GL_FRAMEBUFFER, steps_fb[0]);
	glViewport(0, 0, steps_w, 128);
	glUseProgram(steps_prog.program);
	glUniform2f(uSteps_size_location, window_width, window_height);
	glUniform2f(uStart_location, view[0], view[1]);
	glUniform4f(uRot_location, view[2], view[3], view[4], view[5]);
	u2gl_draw_triangle_strip(&steps_prog, (float *)quad, 4);

	/* their running maximum, back and forth: the last pass writes the
	   second (unit 5) */
	glUseProgram(max_prog.program);
	glUniform1f(uWidth_location, steps_w);
	for (n = 0; n < 7; n++) {
		glBindFramebuffer(GL_FRAMEBUFFER, steps_fb[(n + 1) & 1]);
		glUniform1i(uSrc_location, 4 + (n & 1));
		glUniform1f(uStride_location, 1 << n);
		u2gl_draw_triangle_strip(&max_prog, (float *)quad, 4);
	}

	/* the window */
	glBindFramebuffer(GL_FRAMEBUFFER, 0);
	glViewport(0, 0, window_width, window_height);
	glUseProgram(prog.program);
	glUniform1i(glGetUniformLocation(prog.program, "uSteps"), 5);
	glActiveTexture(GL_TEXTURE3);
	glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
	glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, 256, 1, GL_RGB,
						GL_UNSIGNED_BYTE, rgb);
	glActiveTexture(GL_TEXTURE0);
	glUniform2f(uSize_location, window_width, window_height);
	glUniform1f(uRise_location, rise);
	u2gl_draw_triangle_strip(&prog, (float *)quad, 4);
}
