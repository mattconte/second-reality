/*
 * Second Reality as one program: the parts in demo order with the music
 * playing through, as U2.EXE (MAIN/U2.ASM) ran them. Each part is the
 * separate program's objects linked into a module (srpart_<program>, a DLL
 * on Windows; SrPortPart in common/Jamfile) in parts/, which runs on the
 * shared code (common/, dis/) in this program; its main is loaded from it.
 * Parts not ported yet are placeholders that
 * wait, with the window title naming them, until the music reaches where
 * the next part starts. The right and left arrow keys skip to the next and
 * previous part.
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <setjmp.h>
#ifdef _WIN32
#include <direct.h>
#define chdir _chdir
#define MODULE_SUFFIX ".dll"
#else
#include <unistd.h>
#define MODULE_SUFFIX ".so"
#endif
#include <SDL.h>
#include "glplat.h"
#include "graphics.h"
#include "music.h"
#include "dis.h"
#include "vga.h"


static char *base;		/* second/, where the program is */
static int music;		/* 1 if the music plays */

static char *part_argv[] = { "second", NULL };

/* Log the start of a part with the time and where the music is */
static void logpart(const char *name, const char *what)
{
	int o = 0, r = 0;
	Uint32 t = demo_ticks();

	if (music)
		music_position(&o, &r);
	printf("\n%3u:%02u.%u  %-9s %-15s music %2d/%02d\n", t / 60000,
			t / 1000 % 60, t / 100 % 10, name, what, o, r);
}

static void tune(int t, int order, int row)
{
	music = dis_demomusic(t, order, row);
}

/* A part's main, as its module exports it: SDL's main on Windows, where
   SDL.h renames main SDL_main (in the parts too) */
#define STR(x) #x
#define ENTRY(x) STR(x)

/* Load a part's module and find its main. Its variables are as the program
   started, so a part run before (an arrow key went back) is loaded again;
   the VGA was reset before it (no coppers or presenter in the old copy). */
static int (*load(const char *prog, void **module))(int, char **)
{
	char path[1024];
	int (*part)(int, char **);

	if (*module)
		SDL_UnloadObject(*module);
	snprintf(path, sizeof path, "%sparts/srpart_%s%s", base, prog,
							MODULE_SUFFIX);
	*module = SDL_LoadObject(path);
	part = *module ? (int (*)(int, char **))SDL_LoadFunction(*module,
							ENTRY(main)) : NULL;
	if (!part) {
		fprintf(stderr, "error: %s\n", SDL_GetError());
		exit(1);
	}
	return part;
}

/* Run a part from its directory (relative to second/), where it loads
   its pictures and data */
static void run(const char *name, const char *dir, const char *prog,
							void **module)
{
	char path[1024];
	int (*part)(int, char **) = load(prog, module);

	logpart(name, "");
	snprintf(path, sizeof path, "%s%s", base, dir);
	if (chdir(path) < 0) {
		perror(path);
		exit(1);
	}
	part(1, part_argv);
}

/* Show black for a number of 70 Hz frames */
static void wait_frames(int frames)
{
	Uint32 start = demo_ticks();

	while (demo_ticks() - start < frames * 1000 / 70) {
		glClearColor(0, 0, 0, 1);
		glClear(GL_COLOR_BUFFER_BIT);
		swap_buffers();
	}
}

/* Show black until the music reaches order, row (or wraps around) */
static void wait_music(int order, int row)
{
	int target = order * 64 + row, last = -1;
	Uint32 start = demo_ticks();

	for (;;) {
		int o, r, at;

		if (music) {
			music_position(&o, &r);
			at = o * 64 + r;
			if (at >= target || at < last)
				break;
			last = at;
		} else if (demo_ticks() - start > 2000) {
			break;
		}
		glClearColor(0, 0, 0, 1);
		glClear(GL_COLOR_BUFFER_BIT);
		swap_buffers();
	}
}

/* A part not ported yet: black, named in the window title */
static void missing(const char *name)
{
	char title[80];

	snprintf(title, sizeof title, "Second Reality - %s (not ported)", name);
	SDL_SetWindowTitle(SDL_GL_GetCurrentWindow(), title);
	logpart(name, "(not ported)");
}

/* The demo, as U2.EXE runs it. A part starts where the music is (tune,
   order, row), restarting the music there if it's set (restart) or the
   demo starts at it; a part not ported yet (no part) lasts until the
   music reaches until_order, until_row and then for frames at 70 Hz. The
   start positions after a part that isn't ported, or that ends on its own
   rather than on a sync, are from timed runs. A hidden part runs only when
   named, alone, as U2 U ran DDSTARS. PART(p) names the part's program, p,
   whose module is parts/srpart_p. */
#define PART(p) #p

static const struct step {
	const char *name;
	int restart, tune, order, row;
	const char *dir;
	const char *prog;
	int until_order, until_row, frames;
	int hidden;
} steps[] = {
	/* Skaven's tune. ALKU's titles sync to it (dis_sync 1-4); U2A waits
	   for the ships' cue at order 11, row 47 */
	{ "ALKU",     1, 0,  0,  0, "alku", PART(alku) },
	{ "U2A",      0, 0, 11, 32, "visu/c/scene", PART(u2a) },
	/* after U2A's animation (70 Hz) ends; the explosion waits for
	   dis_sync 10 (order 13) */
	{ "PAM",      0, 0, 12, 45, "pam", PART(pam) },
	/* 32 white frames, then the title picture fades in over 129 */
	{ "BEGLOGO",  0, 0, 13, 22, "beg", PART(beg) },

	/* Purple Motion's tune; GLENZ waits on the title picture for the
	   +++ at order 3 */
	{ "GLENZ",    1, 1,  0,  0, "glenz", PART(glenz) },
	{ "TUNNELI",  0, 1, 13, 49, "tunneli", PART(tun10) },
	{ "TECHNO",   0, 1, 18, 50, "techno", PART(koe) },
	/* PANICEND switches off the troll TECHNO ends on; then U2.EXE waits
	   for the music to pass the +++ at order 41 */
	{ "PANICEND", 0, 1, 37, 50, "panic", PART(panic), 42, 1, 0 },
	{ "MNTSCRL",  0, 1, 42,  1, "forest", PART(mntscrl) },
	{ "LNS&ZOOM", 0, 1, 47, 34, "lens", PART(lens), 62, 0, 0 },
	{ "PLZPART",  0, 1, 62,  0, "plzpart-gl", PART(plzpart) },
	/* the cube, 13 rows after the +++ at order 67 to just before the
	   one at 76 */
	{ "PLZCUBE",  0, 1, 68,  0, "plzcube", PART(plzcube) },
	{ "MINVBALL", 0, 1, 77,  0, "dots", PART(dots) },
	/* after the +++ at order 87, fading out before the one at 92 */
	{ "RAYSCRL",  0, 1, 88,  0, "water", PART(rayscrl) },
	/* after the +++ at order 92, to 8 rows before the one at 97 */
	{ "3DSINFLD", 0, 1, 93,  0, "coman", PART(coman) },
	/* slides in, then wobbles from 4 rows after the +++ at order 97 */
	{ "JPLOGO",   0, 1, 96, 56, "jplogo", PART(jplogo) },

	/* Skaven's tune again, from the city */
	{ "U2E",      1, 0, 18,  0, "visu/c/scene", PART(u2e) },
	/* the hidden part: Skaven's tune from order 70, until Esc */
	{ "DDSTARS",  1, 0, 70,  0, "ddstars", PART(ddstars), 0, 0, 0, 1 },
	/* fades out from 16 rows before the +++ at order 27 */
	{ "ENDLOGO",  0, 0, 25,  0, "end", PART(endlogo) },
	{ "CRED",     0, 0, 26, 56, "cred", PART(cred) },
	/* over the end music, which loops (order 63 jumps to 33), to the
	   scroll text's end */
	{ "ENDSCRL",  0, 0, 43, 63, "endscrl", PART(endscrl) },
};

#define NSTEPS (int)(sizeof steps / sizeof steps[0])

static int current = -1;	/* the step running */
static int skip_to;		/* the step an arrow key chose */
static jmp_buf skipped;

/* The arrow keys: the next (dir 1) or previous (-1) part, but not from
   the first or last or the hidden one. Called from wherever the part
   polls; the part is abandoned there (what it allocated stays allocated)
   and main runs the other from the start, with its music */
static void skip(int dir)
{
	int i = current;

	if (i < 0 || steps[i].hidden)
		return;
	do
		i += dir;
	while (i >= 0 && i < NSTEPS && steps[i].hidden);
	if (i < 0 || i >= NSTEPS)
		return;
	skip_to = i;
	longjmp(skipped, 1);
}

static void usage(void)
{
	int i;

	fprintf(stderr, "usage: second [-d] [-f] [-s WxH] [-u | -t SECS] [-p] "
			"[-v] [part]\n"
			"-f full screen (Cmd+F or Alt+Return toggles), -s the size\n"
			"the parts render at, -d dump frames, -u unthrottled (a 70 Hz\n"
			"frame per frame drawn, the music sped up to follow), -t SECS\n"
			"unthrottled for the first SECS seconds, -p while unthrottled\n"
			"show at most 60 frames a second (the overlay costs less), -v\n"
			"ALKU, PAM, BEGLOGO, PLZCUBE, TECHNO, PANICEND, MNTSCRL,\n"
			"RAYSCRL, 3DSINFLD, JPLOGO, ENDLOGO, CRED, ENDSCRL and DDSTARS at the VGA's resolution, as the original;\n"
			"the right and left arrow keys skip to the next and previous part\n"
			"starts at a part (any case; DDSTARS, the hidden part, runs\n"
			"alone):");
	for (i = 0; i < NSTEPS; i++)
		fprintf(stderr, " %s", steps[i].name);
	fprintf(stderr, "\n");
}

int main(int argc, char **argv)
{
	static void *modules[NSTEPS];	/* (static: kept over the longjmp) */
	int first = 0, i, fresh = 1, optind;

	setvbuf(stdout, NULL, _IOLBF, 0);
	base = SDL_GetBasePath();
	if (!base) {
		fprintf(stderr, "error: %s\n", SDL_GetError());
		return 1;
	}
	if (init_graphics("Second Reality", argc, argv) < 0) {
		usage();
		return 1;
	}
	/* init_graphics took the options; what's left names the part */
	optind = graphics_optind();
	if (optind < argc) {
		for (first = 0; first < NSTEPS; first++)
			if (!SDL_strcasecmp(argv[optind], steps[first].name))
				break;
		if (first == NSTEPS) {
			usage();
			return 1;
		}
	}
	dis_demo();
	set_skip_hook(skip);

	i = first;
	if (setjmp(skipped)) {
		/* an arrow key */
		i = skip_to;
		fresh = 1;
	}
	for (; i < NSTEPS; i++) {
		const struct step *s = &steps[i];

		if (s->hidden && i != first)
			continue;
		current = i;

		/* a part that doesn't follow the one before (the first, or one
		   an arrow key chose) starts with its music, and on a VGA as the
		   program started (none of the last part's screen or coppers),
		   setting up its screen as run alone (dis_alone) */
		if (s->restart || fresh)
			tune(s->tune, s->order, s->row);
		if (fresh)
			vga_reset();
		dis_alone(fresh);
		fresh = 0;
		if (s->prog)
			run(s->name, s->dir, s->prog, &modules[i]);
		else
			missing(s->name);
		wait_music(s->until_order, s->until_row);
		wait_frames(s->frames);
		if (s->hidden)
			break;
	}

	logpart("end", "");
	return 0;
}
