#ifndef U2_GLPLAT_H_
#define U2_GLPLAT_H_

/*
 * The effects are written against OpenGL ES 2.0. On macOS they run on the
 * legacy (2.1) desktop context, which has the same entry points; u2gl's
 * shader compile strips the GLSL ES precision statements.
 */
#ifdef __APPLE__
#define GL_SILENCE_DEPRECATION
#include <OpenGL/gl.h>
#include <OpenGL/glext.h>
#include <OpenGL/glu.h>
#else
#include <GLES2/gl2.h>
#include <GL/glu.h>
#endif

#endif
