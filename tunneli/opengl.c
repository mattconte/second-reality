#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <math.h>
#include "glplat.h"
#include "u2gl.h"

static int view_width;
static int view_height;

static struct u2gl_program pixel_program;

extern float color[256][3];

#define SQRT3 1.7320508075688772F
#define SQRT3_3 0.5773502691896257F

#define FF 3.5f
float obj[9] = {
	0.0f, FF * SQRT3_3, 0.0f,
	-FF / 2, FF * -SQRT3_3 / 2, 0.0f,
	FF / 2, FF * -SQRT3_3 / 2, 0.0f
};

/* The dots of a frame, drawn in one call (flush_pixels): each a triangle
   (obj) around its center, in its color */
#define MAXDOTS (77 * 64)
static float dot_pos[MAXDOTS * 3][2];
static float dot_center[MAXDOTS * 3][2];
static float dot_color[MAXDOTS * 3][3];
static int dots;
static GLint aCenter_location, aColor_location;

static const char vertex_shader[] =
"uniform mat4 pMatrix;\n"
"attribute vec4 aPosition;\n"
"attribute vec2 aCenter;\n"
"attribute vec3 aColor;\n"
"varying vec3 vPosition;\n"
"varying vec4 vCenter;\n"
"varying vec3 vColor;\n"
"\n"
"void main(){\n"
"    vec4 position = pMatrix * aPosition;\n"
"    gl_Position = position;\n"
"    vPosition = vec3(position);\n"
"    vCenter = pMatrix * vec4(aCenter, 0.0, 1.0);\n"
"    vColor = aColor;\n"
"}\n";

static const char pixel_shader[] =
"precision mediump float;\n"
"varying vec3 vPosition;\n"
"varying vec4 vCenter;\n"
"varying vec3 vColor;\n"
"\n"
"void main() {\n"
"    float dist = distance(vPosition, vCenter.xyz);\n"
"    if (dist < 0.005) {\n"
"        gl_FragColor = vec4(vColor * (0.005 - dist) / 0.005, 1.0);\n"
"    } else { gl_FragColor = vec4(0.0); }\n"
"}\n";


int init_opengl()
{
	GLuint v, f;

	view_width = 320;
	view_height = 200;

	v = u2gl_compile_vertex_shader(vertex_shader);
	f = u2gl_compile_fragment_shader(pixel_shader);
	u2gl_create_program(&pixel_program, f, v);
	aCenter_location = glGetAttribLocation(pixel_program.program, "aCenter");
	aColor_location = glGetAttribLocation(pixel_program.program, "aColor");

	glDisable(GL_DEPTH_TEST);
	glEnable(GL_BLEND);
	glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

	glClearColor(.0, .0, .0, 0);

	glUseProgram(pixel_program.program);

	u2gl_projection(0, view_width, 0, view_height, &pixel_program);

	return 0;
}

void clear_screen()
{
	glClear(GL_COLOR_BUFFER_BIT);
}

void draw_pixel(float x, float y, int c)
{
	int i;

	if (dots == MAXDOTS)
		return;
	for (i = 0; i < 3; i++) {
		int v = dots * 3 + i;

		dot_pos[v][0] = x + obj[i * 3];
		dot_pos[v][1] = 200 - y + obj[i * 3 + 1];
		dot_center[v][0] = x;
		dot_center[v][1] = 200 - y;
		memcpy(dot_color[v], color[c], sizeof dot_color[v]);
	}
	dots++;
}

/* Draw the dots draw_pixel gathered, in order (each over those before) */
void flush_pixels(void)
{
	GLuint a = pixel_program.aPosition_location;

	glUseProgram(pixel_program.program);
	glEnableVertexAttribArray(a);
	glVertexAttribPointer(a, 2, GL_FLOAT, GL_FALSE, 0, dot_pos);
	glEnableVertexAttribArray(aCenter_location);
	glVertexAttribPointer(aCenter_location, 2, GL_FLOAT, GL_FALSE, 0,
							dot_center);
	glEnableVertexAttribArray(aColor_location);
	glVertexAttribPointer(aColor_location, 3, GL_FLOAT, GL_FALSE, 0,
							dot_color);
	glDrawArrays(GL_TRIANGLES, 0, dots * 3);
	glDisableVertexAttribArray(aColor_location);
	glDisableVertexAttribArray(aCenter_location);
	glDisableVertexAttribArray(a);
	dots = 0;
}
