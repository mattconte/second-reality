#include <stdio.h>
#include <stdlib.h>
#include <math.h>
#include "glplat.h"
#include "u2gl.h"

static float tex_coords[8];

void u2gl_set_tex_coords(float *coords)
{
	memcpy(tex_coords, coords, 8 * sizeof(float));
}

void u2gl_check_error(char *t)
{
	int e = glGetError();
	if (e != GL_NO_ERROR) {
		fprintf(stderr, "[%s] %s\n", t, gluErrorString(e));
	}
}

void u2gl_draw_triangle_strip(struct u2gl_program *p, float *obj, int num)
{
	glEnableVertexAttribArray(p->aPosition_location);
	glVertexAttribPointer(p->aPosition_location, 3, GL_FLOAT,
				GL_FALSE, 3 * sizeof(float), obj);
	glDrawArrays(GL_TRIANGLE_STRIP, 0, num);
	glDisableVertexAttribArray(p->aPosition_location);
}

void u2gl_draw_triangle_fan(struct u2gl_program *p, float *obj, int num)
{
	glEnableVertexAttribArray(p->aPosition_location);
	glVertexAttribPointer(p->aPosition_location, 3, GL_FLOAT,
				GL_FALSE, 3 * sizeof(float), obj);
	glDrawArrays(GL_TRIANGLE_FAN, 0, num);
	glDisableVertexAttribArray(p->aPosition_location);
}

void u2gl_set_light_position(struct u2gl_program *p, float *pos)
{
	// Normalize position
	float vec[3];
	float size = sqrt(pos[0] * pos[0] + pos[1] * pos[1] + pos[2] * pos[2]);

	vec[0] = pos[0] / size;
	vec[1] = pos[1] / size;
	vec[2] = pos[2] / size;


	glUniform3fv(p->uLight_location, 1, vec);
}

void u2gl_draw_diffuse_triangle_fan(struct u2gl_program *p, float *obj, float *norm, int num)
{
	glEnableVertexAttribArray(p->aPosition_location);
	glVertexAttribPointer(p->aPosition_location, 3, GL_FLOAT,
				GL_FALSE, 3 * sizeof(float), obj);
	glEnableVertexAttribArray(p->aNormal_location);
	glVertexAttribPointer(p->aNormal_location, 3, GL_FLOAT,
				GL_FALSE, 3 * sizeof(float), norm);
	glDrawArrays(GL_TRIANGLE_FAN, 0, num);
	glDisableVertexAttribArray(p->aPosition_location);
}

void u2gl_draw_textured_triangle_strip(struct u2gl_program *p, float *obj, int num)
{
	glEnableVertexAttribArray(p->aPosition_location);
	glVertexAttribPointer(p->aPosition_location, 3, GL_FLOAT,
					0, 3 * sizeof(float), obj);

        glEnableVertexAttribArray(p->aTexPosition_location);
        glVertexAttribPointer(p->aTexPosition_location, 2, GL_FLOAT,
				GL_FALSE, 2 * sizeof(float), (void*)tex_coords);

	glDrawArrays(GL_TRIANGLE_STRIP, 0, num);
	glDisableVertexAttribArray(p->aPosition_location);
	//u2gl_check_error("DRAW_TEXTURED");
}

void u2gl_projection(float left, float right, float bottom, float top, struct u2gl_program *p)
{
	float far = 1000.0f, near = -1000.0f;
	float a = 2.0f / (right - left);
	float b = 2.0f / (top - bottom);
	float c = -2.0f / (far - near);

	float tx = -(right + left) / (right - left);
	float ty = -(top + bottom) / (top - bottom);
	float tz = -(far + near) / (far - near);

	float ortho[16] = {
		a, 0, 0, 0,
		0, b, 0, 0,
		0, 0, c, 0,
		tx, ty, tz, 1
	};

	glUseProgram(p->program);
	glUniformMatrix4fv(p->pMatrix_location, 1, 0, ortho);
}

int u2gl_create_program(struct u2gl_program *p, GLuint v, GLuint f)
{
	char msg[512];
	GLint ok;
	Matrix m;

	p->program = glCreateProgram();
	glAttachShader(p->program, v);
	glAttachShader(p->program, f);
	/* Desktop GL compatibility contexts need attribute 0 enabled to draw */
	glBindAttribLocation(p->program, 0, "aPosition");
	u2gl_check_error("ATTACH");

	glLinkProgram(p->program);
	glGetProgramiv(p->program, GL_LINK_STATUS, &ok);
	if (!ok) {
		glGetProgramInfoLog(p->program, sizeof msg, NULL, msg);
		fprintf(stderr, "program link error: %s\n", msg);
	}

	p->pMatrix_location = glGetUniformLocation(p->program, "pMatrix");
	p->uMatrix_location = glGetUniformLocation(p->program, "uMatrix");
	p->aPosition_location = glGetAttribLocation(p->program, "aPosition");
	p->uColor_location = glGetUniformLocation(p->program, "uColor");
	p->aTexPosition_location = glGetAttribLocation(p->program, "aTexPosition");

	matrix_identity(m);
        u2gl_set_matrix(p, m);

	return 0;
}

/*
 * The shaders are GLSL ES 1.00. Desktop GLSL 1.10/1.20 has no precision
 * qualifiers, so on desktop GL blank out "precision ...;" statements and
 * define the per-declaration qualifiers away.
 */
static void shader_source(GLuint s, const char *p)
{
#ifdef __APPLE__
	static const char *preamble =
		"#version 120\n"
		"#define lowp\n"
		"#define mediump\n"
		"#define highp\n";
	const char *src[2];
	char *copy, *q;

	copy = strdup(p);
	for (q = copy; (q = strstr(q, "precision")) != NULL; ) {
		while (*q && *q != ';')
			*q++ = ' ';
		if (*q == ';')
			*q++ = ' ';
	}

	src[0] = preamble;
	src[1] = copy;
	glShaderSource(s, 2, src, NULL);
	free(copy);
#else
	glShaderSource(s, 1, &p, NULL);
#endif
}

static GLuint compile_shader(GLenum type, const char *p, const char *name)
{
	GLuint s = glCreateShader(type);
	GLint ok;
	char msg[512];

	shader_source(s, p);
	glCompileShader(s);
	glGetShaderiv(s, GL_COMPILE_STATUS, &ok);
	if (!ok) {
		glGetShaderInfoLog(s, sizeof msg, NULL, msg);
		fprintf(stderr, "%s shader error: %s\n", name, msg);
	}

	return s;
}

GLuint u2gl_compile_vertex_shader(const char *p)
{
	return compile_shader(GL_VERTEX_SHADER, p, "vertex");
}

GLuint u2gl_compile_fragment_shader(const char *p)
{
	return compile_shader(GL_FRAGMENT_SHADER, p, "fragment");
}

