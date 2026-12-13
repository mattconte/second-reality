#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <SDL.h>
#include "u2gl.h"
#include "graphics.h"
#include "music.h"

static SDL_Window *window;
static SDL_GLContext context;

char *argv0;
int window_width = 1280;		/* VGA 640x480 doubled */
int window_height = 960;
static int frame_dump = 0;
static int vga = 0;			/* -v: the original VGA resolution */
static int fullscreen = 0;		/* -f, or toggled with Cmd+F, Alt+Return */
static int size_given = 0;
static void (*skip_hook)(int);		/* the arrow keys, in the demo */
static int overlay;			/* O: the music overlay is up */
static int overlay_shown;		/* the screen shows it */
static void refresh_overlay(void);

/* The demo clock: the performance counter (plus clock_offset once -t's
   time is reached), or while fast, vclock */
static int fast;			/* -u, or -t until fast_until, or Space */
static int space_fast;			/* Space held made it fast */
static double fast_secs;		/* -t */
static Uint64 fast_until;
static Uint64 vclock;
static Uint64 clock_offset;		/* (wraps around: a signed difference) */
static Uint64 clock_start;
static Uint64 last_swap;
static int paced;			/* -p: fast, shown at most 60 Hz */
static Uint64 last_shown;		/* (wall clock) */

/* For record.sh (../screcord): with SCRECORD_WAIT the demo
   waits, the window black, until SIGUSR1 says the recording has started */
static volatile sig_atomic_t record_go;

static void dump_frame(void);

static void on_record(int sig)
{
	(void)sig;
	record_go = 1;
}

/* the window up and black until the signal (10 seconds at most) */
static void wait_for_recording(void)
{
	int i;

#ifdef SIGUSR1				/* (screcord is macOS only) */
	signal(SIGUSR1, on_record);
#endif
	for (i = 0; i < 1000 && !record_go; i++) {
		SDL_PumpEvents();
		glClearColor(0, 0, 0, 1);
		glClear(GL_COLOR_BUFFER_BIT);
		SDL_GL_SwapWindow(window);
		SDL_Delay(10);
	}
	if (!record_go)
		fprintf(stderr, "second: no word that the recording started\n");
}

static void close_window(void)
{
	if (context)
		SDL_GL_DeleteContext(context);
	if (window)
		SDL_DestroyWindow(window);

	context = NULL;
	window = NULL;
}

#define OPTIONS "dfps:t:uv"

/* The options, as POSIX getopt (which Windows lacks) takes them: letters
   after a -, together or apart, a value (: in OPTIONS) the rest of the
   argument or the next one; they end at the first argument that isn't one,
   or at --. Returns the next option (? if it's wrong) or -1 at the end. */
static int optind_ = 1;

static int next_option(int argc, char **argv, char **arg)
{
	static int pos = 1;		/* in argv[optind_] */
	const char *spec;
	char *a;
	int c;

	if (optind_ >= argc)
		return -1;
	a = argv[optind_];
	if (pos == 1) {
		if (a[0] != '-' || !a[1])
			return -1;
		if (!strcmp(a, "--")) {
			optind_++;
			return -1;
		}
	}
	c = (unsigned char)a[pos++];
	spec = c != ':' ? strchr(OPTIONS, c) : NULL;
	if (spec && spec[1] == ':') {
		if (a[pos]) {
			*arg = a + pos;
		} else if (optind_ + 1 < argc) {
			*arg = argv[++optind_];
		} else {
			fprintf(stderr, "%s: option requires an argument -- %c\n",
								argv[0], c);
			spec = NULL;
		}
		optind_++;
		pos = 1;
	} else {
		if (!spec)
			fprintf(stderr, "%s: illegal option -- %c\n", argv[0], c);
		if (!a[pos]) {
			optind_++;
			pos = 1;
		}
	}
	return spec ? c : '?';
}

int graphics_optind(void)
{
	return optind_;
}

static int parse_options(int argc, char **argv)
{
	char *optarg = NULL;
	int o;

	while ((o = next_option(argc, argv, &optarg)) != -1) {
		switch (o) {
		case 'd':
			frame_dump = 1;
			break;
		case 'f':
			fullscreen = 1;
			break;
		case 'v':
			vga = 1;
			break;
		case 'p':
			paced = 1;
			break;
		case 'u':
			fast = 1;
			fast_secs = 0;
			break;
		case 't':
			fast = 1;
			fast_secs = atof(optarg);
			if (fast_secs <= 0)
				return -1;
			break;
		case 's':
			if ((strtok(optarg, "x"))) {
				window_width = atoi(optarg);
				window_height = atoi(strtok(NULL, ""));
				size_given = 1;
				printf("window size: %dx%d\n",
						window_width, window_height);
			}
			break;
		default:
			return -1;
		}
	}

	return 0;
}

/* Fast or not from here on, the demo clock carrying on where it is */
static void set_fast(int on)
{
	if (on == fast)
		return;
	if (on)
		vclock = SDL_GetPerformanceCounter() + clock_offset;
	else
		clock_offset = vclock - SDL_GetPerformanceCounter();
	fast = on;
	if (window)
		SDL_GL_SetSwapInterval(on ? 0 : 1);
	if (on)
		music_go_fast();	/* (not fast, music_update sees) */
}

static void check_fast(void)
{
	if (fast && fast_until && vclock >= fast_until) {
		fast_until = 0;
		set_fast(0);
	}
}

Uint64 demo_clock(void)
{
	check_fast();
	return fast ? vclock : SDL_GetPerformanceCounter() + clock_offset;
}

Uint64 demo_clock_freq(void)
{
	return SDL_GetPerformanceFrequency();
}

int demo_fast(void)
{
	check_fast();
	return fast;
}

void demo_wait_until(Uint64 t)
{
	Uint64 now = demo_clock();
	Uint32 ms;

	if (now >= t)
		return;
	refresh_overlay();
	if (fast) {
		vclock = t;
		return;
	}
	ms = (Uint32)((t - now) * 1000 / demo_clock_freq());
	if (ms > 1)
		SDL_Delay(ms - 1);
	while (demo_clock() < t)
		;
}

void demo_delay(Uint32 ms)
{
	refresh_overlay();
	if (fast)
		vclock += demo_clock_freq() * ms / 1000;
	else
		SDL_Delay(ms);
}

Uint32 demo_ticks(void)
{
	if (!clock_start)
		return 0;
	return (Uint32)((demo_clock() - clock_start) * 1000 /
							demo_clock_freq());
}

/* A loop waiting for the music or a retrace, calling nothing that waits,
   takes no time on the virtual clock without this */
void demo_spin(void)
{
	refresh_overlay();
	if (demo_fast())
		vclock += demo_clock_freq() / 10000;
}

static long frames, startus, oldus = -1;
static long adjust = 0;
static long frameus = 1000000 / 70;
static long deltaus;

/* Back to a fresh state for the next part when the demo runs them all in
   one window: default GL state, and frame timing that doesn't count the
   time the previous part and this one's setup took */
static void reset_for_part(void)
{
	glBindFramebuffer(GL_FRAMEBUFFER, 0);
	glViewport(0, 0, window_width, window_height);
	glDisable(GL_BLEND);
	glDisable(GL_DEPTH_TEST);
	glDisable(GL_CULL_FACE);
	glDisable(GL_SCISSOR_TEST);
	glActiveTexture(GL_TEXTURE0);
	glBindTexture(GL_TEXTURE_2D, 0);
	glUseProgram(0);
	glClearColor(0, 0, 0, 1);
	glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

	oldus = -1;
	adjust = 0;
	frameus = 1000000 / 70;
}

int init_graphics(char *caption, int argc, char **argv)
{
	/* the demo opened the window; later parts share it */
	if (window) {
		SDL_SetWindowTitle(window, caption);
		reset_for_part();
		return 0;
	}

	argv0 = argv[0];

	if (parse_options(argc, argv) < 0)
		return -1;
	clock_start = vclock = SDL_GetPerformanceCounter();
	if (fast_secs > 0)
		fast_until = clock_start + (Uint64)(fast_secs *
							demo_clock_freq());

	if (SDL_Init(SDL_INIT_VIDEO) < 0) {
		fprintf(stderr, "error: %s\n", SDL_GetError());
		return -1;
	}

	atexit(SDL_Quit);

	SDL_GL_SetAttribute(SDL_GL_RED_SIZE, 8);
	SDL_GL_SetAttribute(SDL_GL_GREEN_SIZE, 8);
	SDL_GL_SetAttribute(SDL_GL_BLUE_SIZE, 8);
	SDL_GL_SetAttribute(SDL_GL_DEPTH_SIZE, 24);
	SDL_GL_SetAttribute(SDL_GL_DOUBLEBUFFER, 1);
	/* desktop OpenGL 2.1, legacy calls and all; see glplat.h */
	SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK,
					SDL_GL_CONTEXT_PROFILE_COMPATIBILITY);
	SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 2);
	SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 1);

	window = SDL_CreateWindow(caption, SDL_WINDOWPOS_CENTERED,
			SDL_WINDOWPOS_CENTERED, window_width, window_height,
			SDL_WINDOW_OPENGL |
			(fullscreen ? SDL_WINDOW_FULLSCREEN_DESKTOP : 0));
	if (window == NULL) {
		fprintf(stderr, "error: %s\n", SDL_GetError());
		return -1;
	}

	context = SDL_GL_CreateContext(window);
	if (context == NULL) {
		fprintf(stderr, "error: %s\n", SDL_GetError());
		close_window();
		return -1;
	}

	atexit(close_window);
	if (gl_load() < 0)
		return -1;
	SDL_GL_SetSwapInterval(fast ? 0 : 1);
	/* full screen: the parts render at the largest 4:3 size that fits what
	   the window can draw (below a notch), or at -s's, shown centered */
	if (fullscreen && !size_given) {
		int dw, dh;

		SDL_GL_GetDrawableSize(window, &dw, &dh);
		if (dw > 0 && dh > 0) {
			window_height = dh;
			window_width = dh * 4 / 3;
			if (window_width > dw) {
				window_width = dw;
				window_height = dw * 3 / 4;
			}
		}
	}
	/* (a part that never sets it would get the whole screen's) */
	glViewport(0, 0, window_width, window_height);
	if (fullscreen)
		SDL_ShowCursor(SDL_DISABLE);

	if (getenv("SCRECORD_WAIT")) {
		/* the sound going before the recording starts: opened
		   after, it was sometimes missing from the movie */
		music_open();
		wait_for_recording();
	}
	/* the demo starts now */
	clock_start = vclock = SDL_GetPerformanceCounter();
	if (fast_secs > 0)
		fast_until = clock_start + (Uint64)(fast_secs *
							demo_clock_freq());

	return 0;
}


void set_fps(float fps)
{
	frameus = 1000000 / fps;
}

/* When the window is bigger than the parts' size (full screen), the parts
   still draw window_width x window_height in the bottom left corner of the
   back buffer: present_scaled shows that centered, scaled to fit, the rest
   black, and after the swap restore_corner puts the frame back in the
   corner at its size, for the parts that draw over their last frame (U2E
   leaves its letterbox alone). Legacy GL, the state put back as it was.
   The music overlay (O) goes the same way, drawn over the frame shown, so
   the parts never see it in what they draw over. */
/* the frame shown (SHOWN), and while refresh_overlay shows it again, what
   the part has in the back buffer (SAVED) */
enum { SHOWN, SAVED };
static GLuint scaled_tex[2];
static int scaled;			/* the last frame was scaled */

/* draw texture t (copying it first from the corner) at x, y, w x h, the
   rest cleared to black if clear */
static void scaled_blit(int t, int copy, int clear, int x, int y, int w,
							int h, int dw, int dh)
{
	static int tw[2], th[2];
	GLint prog, fb, active;

	glGetIntegerv(GL_CURRENT_PROGRAM, &prog);
	glGetIntegerv(GL_FRAMEBUFFER_BINDING, &fb);
	glGetIntegerv(GL_ACTIVE_TEXTURE, &active);
	glBindFramebuffer(GL_FRAMEBUFFER, 0);
	glActiveTexture(GL_TEXTURE0);
	glPushAttrib(GL_ALL_ATTRIB_BITS);
	glMatrixMode(GL_TEXTURE);
	glPushMatrix();
	glLoadIdentity();
	glMatrixMode(GL_MODELVIEW);
	glPushMatrix();
	glLoadIdentity();
	glMatrixMode(GL_PROJECTION);
	glPushMatrix();
	glLoadIdentity();
	glOrtho(0, dw, 0, dh, -1, 1);
	glUseProgram(0);

	if (!scaled_tex[t] || tw[t] != window_width ||
	    th[t] != window_height) {
		if (!scaled_tex[t])
			glGenTextures(1, &scaled_tex[t]);
		glBindTexture(GL_TEXTURE_2D, scaled_tex[t]);
		glTexImage2D(GL_TEXTURE_2D, 0, GL_RGB, window_width,
				window_height, 0, GL_RGB, GL_UNSIGNED_BYTE, NULL);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
		tw[t] = window_width;
		th[t] = window_height;
	}
	glBindTexture(GL_TEXTURE_2D, scaled_tex[t]);
	if (copy)
		glCopyTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, 0, 0,
				window_width, window_height);

	glDisable(GL_SCISSOR_TEST);
	glDisable(GL_BLEND);
	glDisable(GL_DEPTH_TEST);
	glDisable(GL_CULL_FACE);
	glDisable(GL_ALPHA_TEST);
	glDisable(GL_LIGHTING);
	glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
	glViewport(0, 0, dw, dh);
	if (clear) {
		glClearColor(0, 0, 0, 1);
		glClear(GL_COLOR_BUFFER_BIT);
	}
	glEnable(GL_TEXTURE_2D);
	glTexEnvi(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_REPLACE);
	glBegin(GL_QUADS);
	glTexCoord2f(0, 0);
	glVertex2i(x, y);
	glTexCoord2f(1, 0);
	glVertex2i(x + w, y);
	glTexCoord2f(1, 1);
	glVertex2i(x + w, y + h);
	glTexCoord2f(0, 1);
	glVertex2i(x, y + h);
	glEnd();

	glMatrixMode(GL_PROJECTION);
	glPopMatrix();
	glMatrixMode(GL_MODELVIEW);
	glPopMatrix();
	glMatrixMode(GL_TEXTURE);
	glPopMatrix();
	glPopAttrib();
	glUseProgram(prog);
	glActiveTexture(active);
	glBindFramebuffer(GL_FRAMEBUFFER, fb);
}

/* the frame centered in the drawable, scaled to fit; copy: from the corner
   (a frame shown), else the last one shown again */
static void draw_scaled(int copy, int dw, int dh)
{
	int w, h;

	if ((long)dw * window_height > (long)dh * window_width) {
		h = dh;
		w = dh * window_width / window_height;
	} else {
		w = dw;
		h = dw * window_height / window_width;
	}
	scaled_blit(SHOWN, copy, 1, (dw - w) / 2, (dh - h) / 2, w, h, dw, dh);
	if (overlay)
		music_overlay_draw(dw, dh, SDL_GetWindowTitle(window));
}
static void present_scaled(void)
{
	int dw, dh;

	SDL_GL_GetDrawableSize(window, &dw, &dh);
	scaled = overlay || dw != window_width || dh != window_height;
	if (scaled)
		draw_scaled(1, dw, dh);
}

static void restore_corner(void)
{
	int dw, dh;

	if (!scaled)
		return;
	SDL_GL_GetDrawableSize(window, &dw, &dh);
	scaled_blit(SHOWN, 0, 0, 0, 0, window_width, window_height, dw, dh);
}

/* The overlay while a part waits (on the music in DIS's calls, dis_waitb,
   a retrace) showing no frames: the frame shown last, kept from its scaled
   show, shown again with the overlay over it, at most 60 times a second
   once no frame has been shown for 50 ms. Not a frame: no dump, fps or
   music_update. What the part has in the back buffer meanwhile (a new
   part's black from reset_for_part, as pam waits for the music, or a frame
   half drawn) isn't shown and is put back after the swap. Once more after
   O hides it, to take it off. Turned on while a part waits with the frame
   shown unscaled, it waits for the next frame: there's no copy of the
   frame to show. */
static void refresh_overlay(void)
{
	static Uint64 last_refresh;
	Uint64 now, freq;
	int dw, dh;

	if (!window || !(overlay || overlay_shown) || !scaled)
		return;
	now = SDL_GetPerformanceCounter();
	freq = SDL_GetPerformanceFrequency();
	if (now - last_shown < freq / 20 || now - last_refresh < freq / 60)
		return;
	SDL_GL_GetDrawableSize(window, &dw, &dh);
	/* (the copy, then a draw that leaves it out) */
	scaled_blit(SAVED, 1, 0, 0, 0, 0, 0, dw, dh);
	draw_scaled(0, dw, dh);
	SDL_GL_SwapWindow(window);
	scaled_blit(SAVED, 0, 0, 0, 0, window_width, window_height, dw, dh);
	overlay_shown = overlay;
	last_refresh = now;
}

static void toggle_fullscreen(void)
{
	fullscreen = !fullscreen;
	SDL_SetWindowFullscreen(window,
			fullscreen ? SDL_WINDOW_FULLSCREEN_DESKTOP : 0);
	if (!fullscreen)		/* the parts' size, whatever -f chose */
		SDL_SetWindowSize(window, window_width, window_height);
	SDL_ShowCursor(fullscreen ? SDL_DISABLE : SDL_ENABLE);
}

void swap_buffers()
{
	long us;
	float fps, avg;

	/* fast, a frame shown takes a 70 Hz frame of the demo clock */
	if (demo_fast() && last_swap &&
	    vclock < last_swap + demo_clock_freq() / 70)
		vclock = last_swap + demo_clock_freq() / 70;
	last_swap = demo_clock();
	us = (long)((double)(last_swap - clock_start) * 1000000 /
							demo_clock_freq());
	music_update();		/* (fast, the music plays from this) */

	if (oldus < 0) {
		startus = oldus = us;
		frames = 0;
	}

	/* (frame dumps too: the music plays in real time) */
	deltaus = us - oldus;
	oldus = us;

	if (deltaus > 0) {
		fps = 1000000.0 / deltaus;
		avg = 1000.0 * frames / ((us - startus) / 1000.0);
	} else {
		avg = fps = 0.0;
	}

	frames++;

	if (!fast || frames % 70 == 0)
		printf("fps = %5.1f, avg = %5.1f    \r", fps, avg);

	if (frame_dump)
		dump_frame();
	/* -p, fast: shown only every 60th of a second of wall time (the
	   copies, overlay and swap of showing are most of a fast frame's
	   cost); the frames between leave theirs in the back buffer, as
	   restore_corner would */
	if ((paced || space_fast) && fast && !frame_dump && last_shown &&
	    SDL_GetPerformanceCounter() - last_shown <
					SDL_GetPerformanceFrequency() / 60) {
		glFlush();
	} else {
		present_scaled();
		SDL_GL_SwapWindow(window);
		restore_corner();
		overlay_shown = overlay;
		last_shown = SDL_GetPerformanceCounter();
	}

	/* Most parts never poll; keep the window responsive (Esc quits) */
	poll_event();
}

int adjust_framerate()
{
	int num_frames;

	adjust += deltaus;

	num_frames = adjust / frameus;
	//printf("deltaus=%ld  frameus=%ld  adjust=%ld  num_frames=%d\n", deltaus, frameus, adjust, num_frames);

	adjust -= frameus * num_frames;

	return num_frames;
}

void poll_event()
{
	SDL_Event event;

	while (SDL_PollEvent(&event)) {
		switch (event.type) {
		case SDL_KEYDOWN:
			if (event.key.keysym.sym == SDLK_ESCAPE)
				exit(0);
			if (window && !event.key.repeat &&
			    ((event.key.keysym.sym == SDLK_f &&
			      (event.key.keysym.mod & KMOD_GUI)) ||
			     (event.key.keysym.sym == SDLK_RETURN &&
			      (event.key.keysym.mod & KMOD_ALT))))
				toggle_fullscreen();
			else if (window && !event.key.repeat &&
			    event.key.keysym.sym == SDLK_o &&
			    !(event.key.keysym.mod & (KMOD_GUI | KMOD_CTRL |
							KMOD_ALT))) {
				overlay = !overlay;
				if (overlay && music_overlay_draw(0, 0, NULL) < 0)
					overlay = 0;	/* no music, no overlay */
			} else if (overlay && !event.key.repeat &&
			    event.key.keysym.sym >= SDLK_1 &&
			    event.key.keysym.sym <= SDLK_9)
				music_toggle_mute(music_overlay_channel(
				    event.key.keysym.sym - SDLK_1,
				    (event.key.keysym.mod & KMOD_SHIFT) != 0));
			else if (!event.key.repeat &&
			    event.key.keysym.sym == SDLK_SPACE && !fast) {
				space_fast = 1;
				set_fast(1);
			} else if (skip_hook && !event.key.repeat &&
			    (event.key.keysym.sym == SDLK_RIGHT ||
			     event.key.keysym.sym == SDLK_LEFT))
				skip_hook(event.key.keysym.sym == SDLK_RIGHT ?
									1 : -1);
			break;
		case SDL_KEYUP:
			if (event.key.keysym.sym == SDLK_SPACE && space_fast) {
				space_fast = 0;
				set_fast(0);
			}
			break;
		case SDL_QUIT:
			exit(0);
		}
	}
}

int vga_look(void)
{
	return vga;
}

void set_skip_hook(void (*hook)(int))
{
	skip_hook = hook;
}

static void dump_frame(void)
{
	static char *buffer = NULL;
	static int num;
	char name[80], *src, *dest;
	FILE *f;
	int i;

	if (buffer == NULL) {
		//glReadBuffer(GL_BACK);
		buffer = malloc(4 * window_width * window_height);
		num = 0;
	}

	glReadPixels(0, 0, window_width, window_height, GL_RGBA,
						GL_UNSIGNED_BYTE, buffer);
	u2gl_check_error("glReadPixels");

	snprintf(name, 80, "frame_%06d.raw", num++);
	f = fopen(name, "wb");
	if (f == NULL)
		return;
	
	int bytes_in_row = window_width * 4;
	int bytes_left = window_width * window_height * 4;
	while (bytes_left > 0) {
		int start_of_row = bytes_left - bytes_in_row;

		src = dest = &buffer[start_of_row];

		for (i = 0; i < window_width; i++) {
			unsigned char r = *src++;
			unsigned char g = *src++;
			unsigned char b = *src++;
			src++;

			*dest++ = r;
			*dest++ = g;
			*dest++ = b;
		}

		fwrite (&buffer[start_of_row], 1, window_width * 3, f);
		bytes_left -= bytes_in_row;
	}
	fclose (f);
}

