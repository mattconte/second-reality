/*
 * xBR-lv2 (Hyllian's, after the libretro shader) for paletted pictures:
 * see xbr.h. Edges are found on xbr_pic's colors and blended in
 * xbr_color's; the choice between the two blends is made on xbr_pic's too.
 */

#include <stdlib.h>
#include <string.h>
#include "u2gl.h"
#include "graphics.h"
#include "vga.h"
#include "xbr.h"

extern int window_width, window_height;

static const char xbr_glsl[] =
"float xbr_Y(vec2 q) {\n"
"    return dot(xbr_pic(xbr_index(q)), vec3(14.352, 28.176, 5.472));\n"
"}\n"
"\n"
"vec4 xbr_wd(vec4 a, vec4 b, vec4 c, vec4 d, vec4 e, vec4 f, vec4 g, vec4 h) {\n"
"    return abs(a - b) + abs(a - c) + abs(d - e) + abs(d - f) + 4.0 * abs(g - h);\n"
"}\n"
"\n"
"float xbr_cdf(vec3 a, vec3 b) {\n"
"    return dot(abs(a - b), vec3(1.0));\n"
"}\n"
"\n"
"vec3 xbr(vec2 p) {\n"
"    vec2 q = floor(p), fp = p - q;\n"
	 /* the neighborhood, E the pixel:
		   A1 B1 C1
		A0 A  B  C  C4
		D0 D  E  F  F4
		G0 G  H  I  I4
		   G5 H5 I5 */
"    float lB = xbr_index(q + vec2(0.0, -1.0));\n"
"    float lD = xbr_index(q + vec2(-1.0, 0.0));\n"
"    float lE = xbr_index(q), lF = xbr_index(q + vec2(1.0, 0.0));\n"
"    float lH = xbr_index(q + vec2(0.0, 1.0));\n"
"    vec4 b = vec4(xbr_Y(q + vec2(0.0, -1.0)), xbr_Y(q + vec2(-1.0, 0.0)),\n"
"                  xbr_Y(q + vec2(0.0, 1.0)), xbr_Y(q + vec2(1.0, 0.0)));\n"
"    vec4 c = vec4(xbr_Y(q + vec2(1.0, -1.0)), xbr_Y(q + vec2(-1.0, -1.0)),\n"
"                  xbr_Y(q + vec2(-1.0, 1.0)), xbr_Y(q + vec2(1.0, 1.0)));\n"
"    vec4 e = vec4(xbr_Y(q));\n"
"    vec4 d = b.yzwx, f = b.wxyz, g = c.zwxy, h = b.zwxy, i = c.wxyz;\n"
"    vec4 i4 = vec4(xbr_Y(q + vec2(2.0, 1.0)), xbr_Y(q + vec2(1.0, -2.0)),\n"
"                   xbr_Y(q + vec2(-2.0, -1.0)), xbr_Y(q + vec2(-1.0, 2.0)));\n"
"    vec4 i5 = vec4(xbr_Y(q + vec2(1.0, 2.0)), xbr_Y(q + vec2(2.0, -1.0)),\n"
"                   xbr_Y(q + vec2(-1.0, -2.0)), xbr_Y(q + vec2(-2.0, 1.0)));\n"
"    vec4 h5 = vec4(xbr_Y(q + vec2(0.0, 2.0)), xbr_Y(q + vec2(2.0, 0.0)),\n"
"                   xbr_Y(q + vec2(0.0, -2.0)), xbr_Y(q + vec2(-2.0, 0.0)));\n"
"    vec4 f4 = h5.yzwx;\n"
"\n"
	 /* the lines below which xBR interpolates, smoothed over a pixel of
	    the window */
"    vec4 fx = vec4(1.0, -1.0, -1.0, 1.0) * fp.y + vec4(1.0, 1.0, -1.0, -1.0) * fp.x;\n"
"    vec4 fxl = vec4(1.0, -1.0, -1.0, 1.0) * fp.y + vec4(0.5, 2.0, -0.5, -2.0) * fp.x;\n"
"    vec4 fxu = vec4(1.0, -1.0, -1.0, 1.0) * fp.y + vec4(2.0, 0.5, -2.0, -0.5) * fp.x;\n"
"    float dl = max(0.5 * (fwidth(p.x) + fwidth(p.y)), 1e-4);\n"
"    vec4 delta = vec4(dl);\n"
"    vec4 fx45i = clamp((fx + delta - vec4(1.5, 0.5, -0.5, 0.5) - 0.25) / (2.0 * delta), 0.0, 1.0);\n"
"    vec4 fx45 = clamp((fx + delta - vec4(1.5, 0.5, -0.5, 0.5)) / (2.0 * delta), 0.0, 1.0);\n"
"    vec4 fx30 = clamp((fxl + delta - vec4(1.0, 1.0, -0.5, 0.0)) / (2.0 * delta), 0.0, 1.0);\n"
"    vec4 fx60 = clamp((fxu + delta - vec4(2.0, 0.0, -1.0, 0.5)) / (2.0 * delta), 0.0, 1.0);\n"
"\n"
"    vec4 r0 = vec4(notEqual(e, f)) * vec4(notEqual(e, h));\n"
"    vec4 rl = vec4(notEqual(e, g)) * vec4(notEqual(d, g));\n"
"    vec4 ru = vec4(notEqual(e, c)) * vec4(notEqual(b, c));\n"
"    vec4 w1 = xbr_wd(e, c, g, i, h5, f4, h, f), w2 = xbr_wd(h, d, i5, f, i4, b, e, i);\n"
"    vec4 edri = vec4(lessThanEqual(w1, w2)) * r0;\n"
"    vec4 edr = vec4(lessThan(w1, w2)) * r0;\n"
"    vec4 edrl = vec4(lessThanEqual(2.0 * abs(f - g), abs(h - c))) * rl * edr;\n"
"    vec4 edru = vec4(greaterThanEqual(abs(f - g), 2.0 * abs(h - c))) * ru * edr;\n"
"    vec4 m = max(max(edrl * fx30, edru * fx60), max(edr * fx45, edri * fx45i));\n"
"    vec4 px = vec4(lessThanEqual(abs(e - f), abs(e - h)));\n"
"\n"
	 /* the blend, in the shown colors and in the picture's (to choose
	    between the two) */
"    vec3 E = xbr_color(lE), B = xbr_color(lB), D = xbr_color(lD);\n"
"    vec3 F = xbr_color(lF), H = xbr_color(lH);\n"
"    vec3 pE = xbr_pic(lE), pB = xbr_pic(lB), pD = xbr_pic(lD);\n"
"    vec3 pF = xbr_pic(lF), pH = xbr_pic(lH);\n"
"    vec3 res1 = mix(mix(E, mix(H, F, px.x), m.x), mix(B, D, px.z), m.z);\n"
"    vec3 res2 = mix(mix(E, mix(F, B, px.y), m.y), mix(D, H, px.w), m.w);\n"
"    vec3 pr1 = mix(mix(pE, mix(pH, pF, px.x), m.x), mix(pB, pD, px.z), m.z);\n"
"    vec3 pr2 = mix(mix(pE, mix(pF, pB, px.y), m.y), mix(pD, pH, px.w), m.w);\n"
"    return mix(res1, res2, step(xbr_cdf(pE, pr1), xbr_cdf(pE, pr2)));\n"
"}\n"
"\n";

GLuint xbr_fragment_shader(const char *head, const char *main)
{
	return xbr_fragment_shader2(head, NULL, main);
}

/* (every name in xbr_glsl starts with xbr) */
GLuint xbr_fragment_shader2(const char *head, const char *prefix,
							const char *main)
{
	size_t h = strlen(head), x = strlen(xbr_glsl), m = strlen(main);
	size_t p = prefix ? strlen(prefix) : 0;
	char *s = malloc(h + x + x / 3 * (p + 1) + m + 1), *d;
	const char *q;
	GLuint shader;

	memcpy(s, head, h);
	memcpy(s + h, xbr_glsl, x);
	d = s + h + x;
	for (q = xbr_glsl; prefix && *q; ) {
		if (!strncmp(q, "xbr", 3)) {
			memcpy(d, prefix, p);
			d += p;
			q += 3;
		} else
			*d++ = *q++;
	}
	memcpy(d, main, m + 1);
	shader = u2gl_compile_fragment_shader(s);
	free(s);
	return shader;
}

static const char vga_vertex_shader[] =
"attribute vec4 aPosition;\n"
"\n"
"void main() {\n"
"    gl_Position = vec4(aPosition.xy, 0.0, 1.0);\n"
"}\n";

/* the screen is 320 x uRows (y down) in a 320x400 texture */
static const char vga_head[] =
"precision highp float;\n"
"uniform sampler2D uPix;\n"
"uniform sampler2D uPal;\n"
"uniform sampler2D uPicPal;\n"
"uniform vec2 uSize;\n"
"uniform float uRows;\n"
"\n"
"float xbr_index(vec2 p) {\n"
"    p = clamp(p, vec2(0.0), vec2(319.0, uRows - 1.0));\n"
"    return floor(texture2D(uPix, (p + 0.5) / vec2(320.0, 400.0)).r\n"
"                 * 255.0 + 0.5);\n"
"}\n"
"\n"
"vec3 xbr_color(float l) {\n"
"    return texture2D(uPal, vec2((l + 0.5) / 256.0, 0.5)).rgb;\n"
"}\n"
"\n"
"vec3 xbr_pic(float l) {\n"
"    return texture2D(uPicPal, vec2((l + 0.5) / 256.0, 0.5)).rgb;\n"
"}\n"
"\n";

static const char vga_main[] =
"void main() {\n"
"    vec2 s = vec2(gl_FragCoord.x, uSize.y - gl_FragCoord.y)\n"
"             * vec2(320.0, uRows) / uSize;\n"
"    gl_FragColor = vec4(xbr(s), 1.0);\n"
"}\n";

static struct u2gl_program vga_prog;
static GLuint vga_tex[3];	/* the screen, the DAC, the picture's palette */
static GLint uSize_location, uRows_location;

static void to_rgb(unsigned char *rgb, const unsigned char *pal)
{
	int i;

	for (i = 0; i < 768; i++)
		rgb[i] = (pal[i] & 63) * 255 / 63;
}

static void present_vga(void)
{
	static const float quad[12] = {
		-1, -1, 0,   1, -1, 0,   -1, 1, 0,   1, 1, 0
	};
	static unsigned char pix[320 * 400];
	unsigned char rgb[768];
	int rows = vga_pixels(pix);

	glBindFramebuffer(GL_FRAMEBUFFER, 0);
	glViewport(0, 0, window_width, window_height);
	if (!rows) {			/* (not a 256 color screen) */
		glClearColor(0, 0, 0, 1);
		glClear(GL_COLOR_BUFFER_BIT);
		swap_buffers();
		return;
	}
	to_rgb(rgb, vga_dac);
	glDisable(GL_BLEND);
	glUseProgram(vga_prog.program);
	glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
	glActiveTexture(GL_TEXTURE1);
	glBindTexture(GL_TEXTURE_2D, vga_tex[0]);
	glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, 320, rows, GL_LUMINANCE,
						GL_UNSIGNED_BYTE, pix);
	glActiveTexture(GL_TEXTURE2);
	glBindTexture(GL_TEXTURE_2D, vga_tex[1]);
	glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, 256, 1, GL_RGB,
						GL_UNSIGNED_BYTE, rgb);
	glActiveTexture(GL_TEXTURE3);
	glBindTexture(GL_TEXTURE_2D, vga_tex[2]);
	glActiveTexture(GL_TEXTURE0);
	glUniform2f(uSize_location, window_width, window_height);
	glUniform1f(uRows_location, rows);
	u2gl_draw_triangle_strip(&vga_prog, (float *)quad, 4);
	swap_buffers();
}

void xbr_vga_present(const unsigned char *pal)
{
	unsigned char rgb[768];
	int i;

	if (!pal) {
		vga_set_present(NULL);
		return;
	}
	if (!vga_prog.program) {
		u2gl_create_program(&vga_prog,
			xbr_fragment_shader(vga_head, vga_main),
			u2gl_compile_vertex_shader(vga_vertex_shader));
		glUseProgram(vga_prog.program);
		glUniform1i(glGetUniformLocation(vga_prog.program, "uPix"), 1);
		glUniform1i(glGetUniformLocation(vga_prog.program, "uPal"), 2);
		glUniform1i(glGetUniformLocation(vga_prog.program, "uPicPal"),
									3);
		uSize_location = glGetUniformLocation(vga_prog.program,
								"uSize");
		uRows_location = glGetUniformLocation(vga_prog.program,
								"uRows");
		glGenTextures(3, vga_tex);
		glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
		for (i = 0; i < 3; i++) {
			glActiveTexture(GL_TEXTURE1 + i);
			glBindTexture(GL_TEXTURE_2D, vga_tex[i]);
			if (i == 0)
				glTexImage2D(GL_TEXTURE_2D, 0, GL_LUMINANCE,
					320, 400, 0, GL_LUMINANCE,
					GL_UNSIGNED_BYTE, NULL);
			else
				glTexImage2D(GL_TEXTURE_2D, 0, GL_RGB, 256, 1,
					0, GL_RGB, GL_UNSIGNED_BYTE, NULL);
			glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER,
								GL_NEAREST);
			glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER,
								GL_NEAREST);
			glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S,
							GL_CLAMP_TO_EDGE);
			glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T,
							GL_CLAMP_TO_EDGE);
		}
	}
	to_rgb(rgb, pal);
	glActiveTexture(GL_TEXTURE3);
	glBindTexture(GL_TEXTURE_2D, vga_tex[2]);
	glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, 256, 1, GL_RGB,
						GL_UNSIGNED_BYTE, rgb);
	glActiveTexture(GL_TEXTURE0);
	vga_set_present(present_vga);
}
