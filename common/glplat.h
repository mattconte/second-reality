#ifndef U2_GLPLAT_H_
#define U2_GLPLAT_H_

/*
 * The effects are written against OpenGL ES 2.0 (sr-port's); they run on a
 * desktop OpenGL 2.1 context (init_graphics), which has the same entry
 * points, and u2gl's shader compile strips the GLSL ES precision
 * statements. The presenting and the music overlay (sdl.c,
 * music_overlay.cpp) use 2.1's legacy calls too. Only the headers differ by
 * platform, and on Windows, whose opengl32 has only OpenGL 1.1, the later
 * entry points are looked up when the context is made (gl_load, glload.c)
 * and called through pointers.
 */
#include "srapi.h"

#if defined(__APPLE__)
#define GL_SILENCE_DEPRECATION
#include <OpenGL/gl.h>
#include <OpenGL/glext.h>
#include <OpenGL/glu.h>
#elif defined(_WIN32)
/* GL/gl.h wants windows.h for these; without it, as windows.h's macros
   (near and far among them) clash with the parts' names. SDL's glext then
   doesn't include it either. */
#include <stddef.h>
#ifndef APIENTRY
#define APIENTRY __stdcall
#endif
#ifndef WINGDIAPI
#define WINGDIAPI __declspec(dllimport)
#endif
#ifndef CALLBACK
#define CALLBACK __stdcall
#endif
#include <GL/gl.h>
#include <GL/glu.h>
#include <SDL_opengl_glext.h>
#else
#define GL_GLEXT_PROTOTYPES
#include <GL/gl.h>
#include <GL/glext.h>
#include <GL/glu.h>
#endif

#ifdef __cplusplus
extern "C" {
#endif

/* Look up the entry points after OpenGL 1.1 (Windows; elsewhere they're
   linked): 0, or -1 if one is missing */
SR_API int gl_load(void);

#ifdef __cplusplus
}
#endif

/* The entry points after 1.1 that second uses, (type, name) */
#define GL_LOADED(X) \
	X(PFNGLACTIVETEXTUREPROC, glActiveTexture) \
	X(PFNGLATTACHSHADERPROC, glAttachShader) \
	X(PFNGLBINDATTRIBLOCATIONPROC, glBindAttribLocation) \
	X(PFNGLBINDFRAMEBUFFERPROC, glBindFramebuffer) \
	X(PFNGLCOMPILESHADERPROC, glCompileShader) \
	X(PFNGLCREATEPROGRAMPROC, glCreateProgram) \
	X(PFNGLCREATESHADERPROC, glCreateShader) \
	X(PFNGLDELETEFRAMEBUFFERSPROC, glDeleteFramebuffers) \
	X(PFNGLDELETEPROGRAMPROC, glDeleteProgram) \
	X(PFNGLDISABLEVERTEXATTRIBARRAYPROC, glDisableVertexAttribArray) \
	X(PFNGLENABLEVERTEXATTRIBARRAYPROC, glEnableVertexAttribArray) \
	X(PFNGLFRAMEBUFFERTEXTURE2DPROC, glFramebufferTexture2D) \
	X(PFNGLGENFRAMEBUFFERSPROC, glGenFramebuffers) \
	X(PFNGLGENERATEMIPMAPPROC, glGenerateMipmap) \
	X(PFNGLGETATTRIBLOCATIONPROC, glGetAttribLocation) \
	X(PFNGLGETPROGRAMINFOLOGPROC, glGetProgramInfoLog) \
	X(PFNGLGETPROGRAMIVPROC, glGetProgramiv) \
	X(PFNGLGETSHADERINFOLOGPROC, glGetShaderInfoLog) \
	X(PFNGLGETSHADERIVPROC, glGetShaderiv) \
	X(PFNGLGETUNIFORMLOCATIONPROC, glGetUniformLocation) \
	X(PFNGLLINKPROGRAMPROC, glLinkProgram) \
	X(PFNGLSHADERSOURCEPROC, glShaderSource) \
	X(PFNGLUNIFORM1FPROC, glUniform1f) \
	X(PFNGLUNIFORM1FVPROC, glUniform1fv) \
	X(PFNGLUNIFORM1IPROC, glUniform1i) \
	X(PFNGLUNIFORM2FPROC, glUniform2f) \
	X(PFNGLUNIFORM2FVPROC, glUniform2fv) \
	X(PFNGLUNIFORM3FPROC, glUniform3f) \
	X(PFNGLUNIFORM3FVPROC, glUniform3fv) \
	X(PFNGLUNIFORM4FPROC, glUniform4f) \
	X(PFNGLUNIFORM4FVPROC, glUniform4fv) \
	X(PFNGLUNIFORMMATRIX4FVPROC, glUniformMatrix4fv) \
	X(PFNGLUSEPROGRAMPROC, glUseProgram) \
	X(PFNGLVERTEXATTRIBPOINTERPROC, glVertexAttribPointer)

#ifdef _WIN32
#ifdef __cplusplus
extern "C" {
#endif
#define GL_LOADED_DECLARE(type, name) extern SR_DATA type sr_##name;
GL_LOADED(GL_LOADED_DECLARE)
#ifdef __cplusplus
}
#endif

/* (one for each in GL_LOADED; a call to one that isn't fails to link) */
#define glActiveTexture			sr_glActiveTexture
#define glAttachShader			sr_glAttachShader
#define glBindAttribLocation		sr_glBindAttribLocation
#define glBindFramebuffer		sr_glBindFramebuffer
#define glCompileShader			sr_glCompileShader
#define glCreateProgram			sr_glCreateProgram
#define glCreateShader			sr_glCreateShader
#define glDeleteFramebuffers		sr_glDeleteFramebuffers
#define glDeleteProgram			sr_glDeleteProgram
#define glDisableVertexAttribArray	sr_glDisableVertexAttribArray
#define glEnableVertexAttribArray	sr_glEnableVertexAttribArray
#define glFramebufferTexture2D		sr_glFramebufferTexture2D
#define glGenFramebuffers		sr_glGenFramebuffers
#define glGenerateMipmap		sr_glGenerateMipmap
#define glGetAttribLocation		sr_glGetAttribLocation
#define glGetProgramInfoLog		sr_glGetProgramInfoLog
#define glGetProgramiv			sr_glGetProgramiv
#define glGetShaderInfoLog		sr_glGetShaderInfoLog
#define glGetShaderiv			sr_glGetShaderiv
#define glGetUniformLocation		sr_glGetUniformLocation
#define glLinkProgram			sr_glLinkProgram
#define glShaderSource			sr_glShaderSource
#define glUniform1f			sr_glUniform1f
#define glUniform1fv			sr_glUniform1fv
#define glUniform1i			sr_glUniform1i
#define glUniform2f			sr_glUniform2f
#define glUniform2fv			sr_glUniform2fv
#define glUniform3f			sr_glUniform3f
#define glUniform3fv			sr_glUniform3fv
#define glUniform4f			sr_glUniform4f
#define glUniform4fv			sr_glUniform4fv
#define glUniformMatrix4fv		sr_glUniformMatrix4fv
#define glUseProgram			sr_glUseProgram
#define glVertexAttribPointer		sr_glVertexAttribPointer
#endif

#endif
