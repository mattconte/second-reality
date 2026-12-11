#ifndef U2_GLPLAT_H_
#define U2_GLPLAT_H_

/*
 * The effects are written against OpenGL ES 2.0 (sr-port's); they run on a
 * desktop OpenGL 2.1 context (init_graphics), which has the same entry
 * points, and u2gl's shader compile strips the GLSL ES precision
 * statements. The presenting and the music overlay (sdl.c,
 * music_overlay.cpp) use 2.1's legacy calls too. Only the headers differ by
 * platform (Windows would also need its 2.0 entry points loaded).
 */
#ifdef __APPLE__
#define GL_SILENCE_DEPRECATION
#include <OpenGL/gl.h>
#include <OpenGL/glext.h>
#include <OpenGL/glu.h>
#else
#ifdef _WIN32
#include <windows.h>
#endif
#define GL_GLEXT_PROTOTYPES
#include <GL/gl.h>
#include <GL/glext.h>
#include <GL/glu.h>
#endif

#endif
