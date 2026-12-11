/*
 * The OpenGL entry points after 1.1 (GL_LOADED in glplat.h), looked up
 * through SDL on Windows, whose opengl32 has only 1.1; init_graphics calls
 * gl_load once the context is made. Elsewhere they're linked, and this
 * does nothing.
 */

#include <stdio.h>
#include <SDL.h>
#include "glplat.h"

#ifdef _WIN32
#define GL_LOADED_DEFINE(type, name) SR_DATA type sr_##name;
GL_LOADED(GL_LOADED_DEFINE)

int gl_load(void)
{
	int missing = 0;

#define GL_LOADED_LOOKUP(type, name) \
	sr_##name = (type)SDL_GL_GetProcAddress(#name); \
	if (!sr_##name) { \
		fprintf(stderr, "error: no OpenGL %s\n", #name); \
		missing = 1; \
	}
	GL_LOADED(GL_LOADED_LOOKUP)
	return missing ? -1 : 0;
}
#else
int gl_load(void)
{
	return 0;
}
#endif
