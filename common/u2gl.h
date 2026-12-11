#ifndef U2_OPENGL_H_
#define U2_OPENGL_H_

#include "srapi.h"

#include <string.h>
#include "glplat.h"
#include "matrix.h"

struct u2gl_program {
	GLuint program;
	GLuint pMatrix_location;
	GLuint uMatrix_location;
	GLuint aPosition_location;
	GLuint aNormal_location;
	GLuint uLight_location;
	GLuint uColor_location;
	GLuint uPal_location;
	GLuint aTexPosition_location;
};

static inline void u2gl_set_color(struct u2gl_program *p, GLfloat *c) {
	glUseProgram(p->program);
	glUniform4fv(p->uColor_location, 1, c);
}

static inline void u2gl_set_matrix(struct u2gl_program *p, float *m) {
	glUseProgram(p->program);
	glUniformMatrix4fv(p->uMatrix_location, 1, 0, m);
}

SR_API void	u2gl_set_tex_coords(float *);
SR_API void	u2gl_check_error(char *);
SR_API void	u2gl_draw_triangle_strip(struct u2gl_program *, float *, int);
SR_API void	u2gl_draw_triangle_fan(struct u2gl_program *, float *, int);
SR_API void	u2gl_draw_textured_triangle_strip(struct u2gl_program *, float *, int);
SR_API void	u2gl_draw_diffuse_triangle_fan(struct u2gl_program *, float *, float *, int);
SR_API void	u2gl_set_light_position(struct u2gl_program *, float *);
SR_API void	u2gl_projection(float, float, float, float, struct u2gl_program *);
SR_API int	u2gl_create_program(struct u2gl_program *, GLuint, GLuint);
SR_API GLuint	u2gl_compile_vertex_shader(const char *);
SR_API GLuint	u2gl_compile_fragment_shader(const char *);

#endif
