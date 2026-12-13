/*
 * The music overlay (O in any part, from common/sdl.c), for debugging the
 * music: claudemod's (modoverlay.h), what its replayer is doing, drawn over
 * the picture. Above it, the part (the window title), the demo's time, the
 * module file and name, the time and player ticks (DIS's music frames) since
 * the tune started. While it's up, 1-9 and Shift+1-9 mute and unmute
 * channels (sdl.c); there's no paging, ← and → skipping parts.
 *
 * The window is OpenGL's, so the overlay is drawn by a software SDL renderer
 * into a surface the drawable's size, and the part of it drawn over goes up
 * as a texture, put over the picture with legacy GL, the GL state put back
 * as it was. SDL's blending onto the cleared surface leaves its colors
 * premultiplied by its alpha.
 */

#include <SDL.h>
#include <stdio.h>
#include "glplat.h"
#include "xmplayer.h"
#include "modoverlay.h"
#include "graphics.h"
#include "music.h"
#include "music_player.h"

namespace {

xm::ModOverlay overlay;
SDL_Surface *surface;		/* drawn into by renderer */
SDL_Renderer *renderer;
GLuint texture;			/* the surface's size */
int drawn[4];			/* x, y, w, h: where the overlay is */

/* The surface, renderer and texture for a dw x dh drawable */
bool make_target(int dw, int dh)
{
	if (surface && (surface->w != dw || surface->h != dh)) {
		overlay.release();
		SDL_DestroyRenderer(renderer);
		SDL_FreeSurface(surface);
		renderer = NULL;
		surface = NULL;
	}
	if (!surface) {
		surface = SDL_CreateRGBSurfaceWithFormat(0, dw, dh, 32,
						SDL_PIXELFORMAT_RGBA32);
		if (!surface)
			return false;
		SDL_FillRect(surface, NULL, 0);
		renderer = SDL_CreateSoftwareRenderer(surface);
		if (!renderer) {
			SDL_FreeSurface(surface);
			surface = NULL;
			return false;
		}
		drawn[2] = drawn[3] = 0;
		if (texture && glIsTexture(texture))
			glDeleteTextures(1, &texture);
		texture = 0;
	}
	/* (made again if a part has deleted it) */
	if (!texture || !glIsTexture(texture)) {
		glGenTextures(1, &texture);
		glBindTexture(GL_TEXTURE_2D, texture);
		glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, dw, dh, 0, GL_RGBA,
						GL_UNSIGNED_BYTE, NULL);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER,
								GL_NEAREST);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER,
								GL_NEAREST);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S,
							GL_CLAMP_TO_EDGE);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T,
							GL_CLAMP_TO_EDGE);
	}
	return true;
}

/* The drawn part of the surface into the texture and over the drawable */
void put(int dw, int dh)
{
	const int x = drawn[0], y = drawn[1], w = drawn[2], h = drawn[3];

	if (w <= 0 || h <= 0)
		return;

	/* 2D over the window, the parts' GL state saved */
	GLint prog, fb, active;
	glGetIntegerv(GL_CURRENT_PROGRAM, &prog);
	glGetIntegerv(GL_FRAMEBUFFER_BINDING, &fb);
	glGetIntegerv(GL_ACTIVE_TEXTURE, &active);
	glBindFramebuffer(GL_FRAMEBUFFER, 0);
	glActiveTexture(GL_TEXTURE0);
	glPushAttrib(GL_ALL_ATTRIB_BITS);
	glPushClientAttrib(GL_CLIENT_PIXEL_STORE_BIT);
	glMatrixMode(GL_TEXTURE);
	glPushMatrix();
	glLoadIdentity();
	glMatrixMode(GL_MODELVIEW);
	glPushMatrix();
	glLoadIdentity();
	glMatrixMode(GL_PROJECTION);
	glPushMatrix();
	glLoadIdentity();
	glOrtho(0, dw, dh, 0, -1, 1);
	glUseProgram(0);
	glViewport(0, 0, dw, dh);
	glDisable(GL_SCISSOR_TEST);
	glDisable(GL_DEPTH_TEST);
	glDisable(GL_STENCIL_TEST);
	glDisable(GL_CULL_FACE);
	glDisable(GL_ALPHA_TEST);
	glDisable(GL_LIGHTING);
	glDisable(GL_FOG);
	glPolygonMode(GL_FRONT_AND_BACK, GL_FILL);
	glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
	glEnable(GL_BLEND);
	glBlendFunc(GL_ONE, GL_ONE_MINUS_SRC_ALPHA);	/* premultiplied */
	glEnable(GL_TEXTURE_2D);
	glTexEnvi(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_REPLACE);

	glBindTexture(GL_TEXTURE_2D, texture);
	glPixelStorei(GL_UNPACK_ALIGNMENT, 4);
	glPixelStorei(GL_UNPACK_ROW_LENGTH, surface->pitch / 4);
	glPixelStorei(GL_UNPACK_SKIP_ROWS, y);
	glPixelStorei(GL_UNPACK_SKIP_PIXELS, x);
	glTexSubImage2D(GL_TEXTURE_2D, 0, x, y, w, h, GL_RGBA,
					GL_UNSIGNED_BYTE, surface->pixels);

	const float s0 = (float)x / dw, s1 = (float)(x + w) / dw;
	const float t0 = (float)y / dh, t1 = (float)(y + h) / dh;

	glBegin(GL_QUADS);
	glTexCoord2f(s0, t0);
	glVertex2i(x, y);
	glTexCoord2f(s1, t0);
	glVertex2i(x + w, y);
	glTexCoord2f(s1, t1);
	glVertex2i(x + w, y + h);
	glTexCoord2f(s0, t1);
	glVertex2i(x, y + h);
	glEnd();

	glMatrixMode(GL_PROJECTION);
	glPopMatrix();
	glMatrixMode(GL_MODELVIEW);
	glPopMatrix();
	glMatrixMode(GL_TEXTURE);
	glPopMatrix();
	glPopClientAttrib();
	glPopAttrib();
	glUseProgram(prog);
	glActiveTexture(active);
	glBindFramebuffer(GL_FRAMEBUFFER, fb);
}

} // namespace

extern "C" int music_overlay_draw(int dw, int dh, const char *title)
{
	/* (these lock the audio themselves) */
	const int rate = music_rate();
	const double secs = rate ? (double)music_samples() / rate : 0;
	const long frames = music_ticks();
	const char *file;
	char l1[200], l2[200];

	const xm::XMPlayer *p = music_lock_player(&file);
	const bool music = p && overlay.snapshot(p, music_heard_sample(), rate);
	music_unlock_player();
	if (!music)
		return -1;
	if (dw <= 0 || dh <= 0)		/* (asking if there's music) */
		return 0;
	if (!make_target(dw, dh))
		return 0;

	snprintf(l1, sizeof l1, "%s   demo %.2f s", title ? title : "",
							demo_ticks() / 1000.0);
	snprintf(l2, sizeof l2, "%s  \"%s\"   %.2f s  mframe %ld", file,
					overlay.moduleName(), secs, frames);

	/* readable: at least a font pixel a point (2 on a Retina screen) */
	SDL_Window *window = SDL_GL_GetCurrentWindow();
	int ww = 0, wh = 0;
	if (window)
		SDL_GetWindowSize(window, &ww, &wh);

	/* clear where it was, draw it again */
	if (drawn[2] > 0 && drawn[3] > 0) {
		SDL_Rect was = { drawn[0], drawn[1], drawn[2], drawn[3] };
		SDL_FillRect(surface, &was, 0);
	}
	overlay.draw(renderer, ww > 0 ? (dw + ww / 2) / ww : 1, l1, l2, NULL,
									drawn);
	SDL_RenderFlush(renderer);	/* (SDL batches what's drawn) */
	put(dw, dh);
	return 0;
}

/* The channel that 1-9 (key 0-8), with Shift the 10th on, mutes; -1 for
   none */
extern "C" int music_overlay_channel(int key, int shift)
{
	return overlay.channel(key, shift != 0);
}
