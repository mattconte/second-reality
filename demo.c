/*
 * Second Reality as one program: the parts in demo order with the music
 * playing through, as U2.EXE (MAIN/U2.ASM) ran them. The parts are the
 * separate programs' objects, pre-linked with main renamed <program>_main
 * (SrPortPart in common/Jamfile). Parts not ported yet are placeholders that
 * wait, with the window title naming them, until the music reaches where
 * the next part starts. The right and left arrow keys skip to the next and
 * previous part.
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <unistd.h>
#include <setjmp.h>
#include <mach-o/getsect.h>
#include <mach-o/ldsyms.h>
#include <SDL.h>
#include "glplat.h"
#include "graphics.h"
#include "music.h"
#include "dis.h"
#include "vga.h"

int alku_main(int, char **);
int u2a_main(int, char **);
int pam_main(int, char **);
int beg_main(int, char **);
int panic_main(int, char **);
int mntscrl_main(int, char **);
int plzcube_main(int, char **);
int rayscrl_main(int, char **);
int coman_main(int, char **);
int jplogo_main(int, char **);
int endlogo_main(int, char **);
int cred_main(int, char **);
int endscrl_main(int, char **);
int ddstars_main(int, char **);
int glenz_main(int, char **);
int tun10_main(int, char **);
int koe_main(int, char **);
int lens_main(int, char **);
int plzpart_main(int, char **);
int dots_main(int, char **);
int u2e_main(int, char **);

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

/* Run a part from its directory (relative to second/), where it loads
   its pictures and data */
static void run(const char *name, const char *dir,
						int (*part)(int, char **))
{
	char path[1024];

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

/* A part's variables as the program started, so it can run again: its
   pre-linked object put them in sections __srd_<prog> (data), __srb_<prog>
   and __src_<prog> (zeroed), SrPortPrelink in common/Jamfile */
#define MAXSAVED 32

static struct saved {
	const char *prog;
	struct {
		unsigned char *at, *copy;
		unsigned long size;
	} sect[3];
} saved[MAXSAVED];
static int nsaved;

static struct saved *find_vars(const char *prog)
{
	int i;

	for (i = 0; i < nsaved; i++)
		if (!strcmp(saved[i].prog, prog))
			return &saved[i];
	return NULL;
}

static void save_vars(const char *prog)
{
	static const char *const kind[3] = { "__srd_", "__srb_", "__src_" };
	struct saved *s;
	unsigned long total = 0;
	char name[17];
	int k;

	if (find_vars(prog) || nsaved == MAXSAVED)
		return;
	s = &saved[nsaved++];
	s->prog = prog;
	for (k = 0; k < 3; k++) {
		snprintf(name, sizeof name, "%s%s", kind[k], prog);
		s->sect[k].at = getsectiondata(&_mh_execute_header, "__DATA",
						name, &s->sect[k].size);
		if (!s->sect[k].at)
			s->sect[k].size = 0;
		if (s->sect[k].size) {
			s->sect[k].copy = malloc(s->sect[k].size);
			memcpy(s->sect[k].copy, s->sect[k].at, s->sect[k].size);
		}
		total += s->sect[k].size;
	}
	if (!total)
		fprintf(stderr, "warning: no variables found for %s\n", prog);
}

static void restore_vars(const char *prog)
{
	struct saved *s = find_vars(prog);
	int k;

	if (s)
		for (k = 0; k < 3; k++)
			if (s->sect[k].size)
				memcpy(s->sect[k].at, s->sect[k].copy,
							s->sect[k].size);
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
   named, alone, as U2 U ran DDSTARS. PART(p) is the part's entry point,
   p_main, and its program's name, p, which names its variables' sections
   (save_vars). */
#define PART(p) p##_main, #p

static const struct step {
	const char *name;
	int restart, tune, order, row;
	const char *dir;
	int (*part)(int, char **);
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

/* A part's variables, and those of srvisu for u2a and u2e, which share it
   (srpart_visu.o in visu/Jamfile) */
static void save_step(const struct step *s)
{
	if (s->prog)
		save_vars(s->prog);
	if (!strncmp(s->dir, "visu/", 5))
		save_vars("visu");
}

static void restore_step(const struct step *s)
{
	if (s->prog)
		restore_vars(s->prog);
	if (!strncmp(s->dir, "visu/", 5))
		restore_vars("visu");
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
	int first = 0, i, fresh = 1;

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
	if (optind < argc) {
		for (first = 0; first < NSTEPS; first++)
			if (!strcasecmp(argv[optind], steps[first].name))
				break;
		if (first == NSTEPS) {
			usage();
			return 1;
		}
	}
	dis_demo();
	for (i = 0; i < NSTEPS; i++)
		save_step(&steps[i]);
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
		restore_step(s);
		if (s->part)
			run(s->name, s->dir, s->part);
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
