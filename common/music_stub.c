/*
 * Stands in for music.cpp when claudemod's replayer isn't there (see the
 * Makefile's CLAUDEMOD). It plays nothing but keeps the music's time: it
 * reads the module's order list and patterns and steps through them on the
 * clock as the replayer would (speed, tempo, jumps, breaks, pattern delays),
 * so the parts' syncs to the music (dis_musplus, dis_sync, dis_getmframe)
 * and the demo's sequence still line up. S3M only, which is all Second
 * Reality has.
 */

#include <SDL.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "graphics.h"
#include "music.h"

#define RATE	44100		/* the replayer's mixing rate */

/* What a row does to the timing */
struct row {
	unsigned char speed;	/* Axx, 0: unchanged */
	unsigned char tempo;	/* Txx, 0: unchanged */
	unsigned char delay;	/* SEx: the row repeats this many times */
	short jump;		/* Bxx: the order to go to, or -1 */
	short brk;		/* Cxx: the row to go to, or -1 */
};

static const struct row empty_row = { 0, 0, 0, -1, -1 };

/* The module */
static unsigned char orders[256];
static int norders;
static struct row (*patterns)[64];
static int npatterns;
static int initial_speed, initial_tempo;

/* The sequencer */
static int order, row, tick, speed, tempo, rowticks;

/* The clock */
static int playing;
static Uint64 start;		/* performance counter at music_play */
static long elapsed;		/* output samples since music_play */
static long stepped;		/* samples covered by the ticks stepped */
static long ticks;		/* ticks stepped since music_play */

static unsigned get16(const unsigned char *p)
{
	return p[0] | p[1] << 8;
}

/* The timing effects of one pattern */
static void load_pattern(struct row *rows, const unsigned char *d, size_t len,
								size_t off)
{
	size_t i = off + 2;	/* past the packed length */
	int r = 0;

	while (r < 64 && i < len) {
		unsigned char b = d[i++];
		unsigned cmd, info;

		if (b == 0) {
			r++;
			continue;
		}
		if (b & 32)
			i += 2;		/* note, instrument */
		if (b & 64)
			i += 1;		/* volume */
		if (!(b & 128))
			continue;
		if (i + 2 > len)
			break;
		cmd = d[i];
		info = d[i + 1];
		i += 2;

		switch (cmd) {
		case 1:			/* A: speed */
			if (info)
				rows[r].speed = info;
			break;
		case 2:			/* B: jump to order */
			rows[r].jump = info;
			break;
		case 3:			/* C: break to row, in BCD */
			rows[r].brk = (info >> 4) * 10 + (info & 15);
			if (rows[r].brk > 63)
				rows[r].brk = 0;
			break;
		case 19:		/* S: SEx pattern delay */
			if ((info >> 4) == 0xe && !rows[r].delay)
				rows[r].delay = info & 15;
			break;
		case 20:		/* T: tempo (below 20h are slides) */
			if (info >= 0x20)
				rows[r].tempo = info;
			break;
		}
	}
}

static int load(const char *path)
{
	FILE *f = fopen(path, "rb");
	unsigned char *d = NULL;
	unsigned nord, nins, npat, i;
	size_t len, pp;
	long size;

	if (!f)
		return -1;
	if (fseek(f, 0, SEEK_END) == 0 && (size = ftell(f)) > 0 &&
					fseek(f, 0, SEEK_SET) == 0 &&
					(d = malloc(size)) != NULL &&
					fread(d, 1, size, f) == (size_t)size)
		len = size;
	else
		len = 0;
	fclose(f);

	if (len < 0x60 || memcmp(d + 0x2c, "SCRM", 4) != 0) {
		free(d);
		return -1;
	}
	nord = get16(d + 0x20);
	nins = get16(d + 0x22);
	npat = get16(d + 0x24);
	pp = 0x60 + nord + nins * 2;	/* the pattern pointers */
	if (pp + npat * 2 > len || nord == 0) {
		free(d);
		return -1;
	}

	norders = nord < 256 ? nord : 256;
	memcpy(orders, d + 0x60, norders);
	initial_speed = d[0x31] ? d[0x31] : 6;
	initial_tempo = d[0x32] >= 0x20 ? d[0x32] : 125;

	free(patterns);
	npatterns = npat;
	patterns = malloc((npat ? npat : 1) * sizeof *patterns);
	for (i = 0; i < npat; i++) {
		size_t off = (size_t)get16(d + pp + i * 2) * 16;
		int r;

		for (r = 0; r < 64; r++)
			patterns[i][r] = empty_row;
		if (off && off + 2 <= len)
			load_pattern(patterns[i], d, len, off);
	}
	free(d);
	return 0;
}

/* Settle on a playable order: skip +++ (254) markers; --- (255) and the end
   of the list go back to order 0, as in ST3 */
static void resolve_order(void)
{
	int guard;

	for (guard = 0; guard <= 256; guard++) {
		if (order >= norders)
			order = 0;
		if (orders[order] == 254) {
			order++;
			continue;
		}
		if (orders[order] == 255 && order > 0) {
			order = 0;
			continue;
		}
		break;
	}
}

static const struct row *current_row(void)
{
	int p = orders[order];

	return p < npatterns ? &patterns[p][row] : &empty_row;
}

/* Play a tick: the row's effects on its first tick, then on to the next
   tick, row or order. Returns the tick's length in samples. */
static int step_tick(void)
{
	const struct row *r = current_row();
	int length;

	if (tick == 0) {
		if (r->speed)
			speed = r->speed;
		if (r->tempo)
			tempo = r->tempo;
		rowticks = speed * (1 + r->delay);
	}
	length = RATE * 5 / (tempo * 2);

	if (++tick < rowticks)
		return length;
	tick = 0;
	if (r->jump >= 0 || r->brk >= 0) {
		order = r->jump >= 0 ? r->jump : order + 1;
		row = r->brk >= 0 ? r->brk : 0;
	} else if (++row == 64) {
		row = 0;
		order++;
	} else {
		return length;
	}
	resolve_order();
	return length;
}

/* To the start of the song the order is in (songs are split by ---) */
static void rewind_song(int to)
{
	int i;

	order = 0;
	for (i = to - 1; i >= 0; i--) {
		if (orders[i] == 255) {
			order = i + 1;
			break;
		}
	}
	resolve_order();
	row = tick = 0;
	speed = initial_speed;
	tempo = initial_tempo;
	rowticks = speed;
}

/* Play from the start of the song up to an order and row, as the replayer's
   seek does, so the speed and tempo there are right */
static int seek(int to_order, int to_row)
{
	long n;

	if (to_order < 0 || to_order >= norders)
		return 0;
	/* on a +++ marker, play from the next order */
	while (to_order < norders && orders[to_order] == 254) {
		to_order++;
		to_row = 0;
	}
	rewind_song(to_order);
	for (n = 0; n < 256L * 256 * 32; n++) {
		if (order == to_order && row == to_row && tick == 0)
			return 1;
		step_tick();
	}
	rewind_song(0);
	return 0;
}

/* Catch the sequencer up with the clock */
static void update(void)
{
	Uint64 now;

	if (!playing)
		return;
	now = demo_clock();
	elapsed = (long)((double)(now - start) * RATE / demo_clock_freq());
	while (stepped <= elapsed) {
		stepped += step_tick();
		ticks++;
	}
}

/* The modules are in second/main; the parts run from second/<part> or
   deeper (visu/c/scene), so look up from the program and the current
   directory */
static int find_module(const char *name, char *path, size_t size)
{
	char *base = SDL_GetBasePath();
	const char *bases[2];
	int b, i;

	bases[0] = base;
	bases[1] = "./";
	for (b = 0; b < 2; b++) {
		char up[16] = "";

		if (!bases[b])
			continue;
		for (i = 0; i < 5; i++, strcat(up, "../")) {
			FILE *f;

			snprintf(path, size, "%s%smain/%s", bases[b], up, name);
			if ((f = fopen(path, "rb")) != NULL) {
				fclose(f);
				SDL_free(base);
				return 0;
			}
		}
	}
	SDL_free(base);
	return -1;
}

int music_play(const char *name, int order, int row)
{
	char path[1024];

	if (find_module(name, path, sizeof path) < 0) {
		fprintf(stderr, "music: can't find main/%s\n", name);
		return -1;
	}
	if (load(path) < 0) {
		fprintf(stderr, "music: can't load %s\n", path);
		return -1;
	}
	if (!seek(order, row))
		fprintf(stderr, "music: %s has no order %d row %d\n",
							name, order, row);
	start = demo_clock();
	elapsed = stepped = ticks = 0;
	playing = 1;
	update();
	return 0;
}

void music_open(void)
{
}

void music_go_fast(void)
{
}

void music_update(void)
{
	update();
}

void music_position(int *o, int *r)
{
	if (!playing) {
		*o = *r = 0;
		return;
	}
	update();
	*o = order;
	*r = row;
}

int music_order_entry(int o)
{
	if (!playing || o < 0 || o >= norders)
		return -1;
	return orders[o];
}

long music_samples(void)
{
	update();
	return elapsed;
}

long music_ticks(void)
{
	update();
	return ticks;
}

int music_rate(void)
{
	return playing ? RATE : 0;
}

/* No replayer, no overlay */
int music_overlay_draw(int dw, int dh, const char *title)
{
	(void)dw;
	(void)dh;
	(void)title;
	return -1;
}

int music_overlay_channel(int key, int shift)
{
	(void)key;
	(void)shift;
	return -1;
}

void music_toggle_mute(int channel)
{
	(void)channel;
}
