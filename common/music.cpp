#include <SDL.h>
#include <stdio.h>
#include <stdlib.h>
#include <string>
#include "xmplayer.h"
#include "graphics.h"
#include "music.h"
#include "music_player.h"

static xm::XMPlayer *player;
static SDL_AudioDeviceID device;
static int rate;
static std::string tune;		/* the module's file name */

/* For the overlay's scopes: when the audio callback handed over its last
   buffer (performance counter) and the player's sample count after it */
static Uint64 handed_at;
static uint64_t handed_end;
static int handed_frames;

/* The channels muted from the overlay (1-9), for every tune */
static unsigned muted;

/* Snapshot of the replayer taken in the audio callback, read under the
   device lock */
static int now_order, now_row;
static long samples;

/* Player ticks ("frames" to Scream Tracker and STMIK, whose np_zframe is
   DIS's music frame) since music_play */
static long ticks;
static int last_order, last_row, last_tick;

/* Fast (-u, -t), catch_up renders the music as far as the demo clock has
   got since music_play (start), into the ring, and the audio callback plays
   it on the wall clock, time-stretched to follow the demo (stretch) */
static int manual;
static Uint64 start;

/* The time-stretcher: WSOLA. Each output hop is the tail of the last grain
   (a Hann window of GRAIN frames from the ring) plus the head of the next,
   so the windows sum to 1. The next grain's nominal start, pos, advances by
   the speed times HOP; the grain is taken from within SEEK of it where it
   best continues the last one (normalized cross-correlation over CMP
   frames, mono), so the waveform stays in phase and the pitch is kept. The
   speed is the music buffered ahead of pos over LAG: it settles where the
   demo goes, the sound about LAG behind the picture. */
enum {
	RING = 1 << 21,		/* frames (47 s at 44.1 kHz) */
	GRAIN = 2048,
	HOP = GRAIN / 2,
	SEEK = 512,
	CMP = 1024
};
static const double LAG = 0.12;		/* seconds */
static int16_t ring[RING * 2];		/* stereo */
static long long ring_end;		/* frames written into it, ever */
static double pos;
static long long last_grain = -1;	/* where the last grain started */
static float tail[HOP * 2];		/* its second half, windowed */
static int16_t hop_out[HOP * 2];
static int hop_left;			/* frames of hop_out not handed over */
static int starved = 1;			/* waiting for LAG to build up */
static float hann[GRAIN];

static void reset_stretch(void)
{
	ring_end = 0;
	pos = 0;
	last_grain = -1;
	SDL_memset(tail, 0, sizeof tail);
	hop_left = 0;
	starved = 1;
}

static inline float ring_at(long long i, int c)
{
	return ring[(i & (RING - 1)) * 2 + c];
}

static inline float ring_mono(long long i)
{
	return ring_at(i, 0) + ring_at(i, 1);
}

/* the frame near pos where a grain best continues the last one */
static long long best_grain(void)
{
	static float want[CMP], got[2 * SEEK + CMP];
	long long from = (long long)pos - SEEK;
	int best = SEEK;

	if (last_grain < 0)
		return (long long)pos;
	for (int i = 0; i < CMP; i++)
		want[i] = ring_mono(last_grain + HOP + i);
	for (int i = 0; i < 2 * SEEK + CMP; i++)
		got[i] = ring_mono(from + i);

	/* coarsely (every other start, every fourth frame), then around the
	   best of those */
	for (int pass = 0; pass < 2; pass++) {
		int lo = pass ? best - 2 : 0;
		int hi = pass ? best + 2 : 2 * SEEK;
		int step = pass ? 1 : 2, stride = pass ? 1 : 4;
		double best_score = -1e30;

		if (lo < 0)
			lo = 0;
		if (hi > 2 * SEEK)
			hi = 2 * SEEK;
		for (int d = lo; d <= hi; d += step) {
			double xy = 0, yy = 1;

			for (int i = 0; i < CMP; i += stride) {
				xy += want[i] * got[d + i];
				yy += got[d + i] * got[d + i];
			}
			xy /= SDL_sqrt(yy);
			if (xy > best_score) {
				best_score = xy;
				best = d;
			}
		}
	}
	return from + best;
}

static void stretch_hop(void)
{
	double ahead = ring_end - pos, lag = LAG * rate;

	if (!hann[1])
		for (int i = 0; i < GRAIN; i++)
			hann[i] = 0.5f - 0.5f * SDL_cosf(2 * 3.14159265f *
								i / GRAIN);

	/* the demo has stalled (or not started): fade out and wait for
	   LAG to build up again */
	if (ahead < SEEK + GRAIN || (starved && ahead < lag)) {
		for (int i = 0; i < HOP * 2; i++)
			hop_out[i] = (int16_t)tail[i];
		SDL_memset(tail, 0, sizeof tail);
		last_grain = -1;
		starved = 1;
		hop_left = HOP;
		return;
	}
	starved = 0;

	long long q = best_grain();
	for (int i = 0; i < HOP; i++)
		for (int c = 0; c < 2; c++) {
			float v = tail[i * 2 + c] + hann[i] * ring_at(q + i, c);

			hop_out[i * 2 + c] = (int16_t)(v > 32767 ? 32767 :
						v < -32768 ? -32768 : v);
			tail[i * 2 + c] = hann[HOP + i] *
						ring_at(q + HOP + i, c);
		}
	last_grain = q;
	pos += ahead / lag * HOP;
	hop_left = HOP;
}

static void stretch(int16_t *out, int frames)
{
	while (frames > 0) {
		if (!hop_left)
			stretch_hop();
		int n = frames < hop_left ? frames : hop_left;

		SDL_memcpy(out, hop_out + (HOP - hop_left) * 2, n * 4);
		out += n * 2;
		frames -= n;
		hop_left -= n;
	}
}

/* (under the device lock) */
static void ring_write(const int16_t *s, int n)
{
	for (int i = 0; i < n; i++) {
		long long at = (ring_end + i) & (RING - 1);

		ring[at * 2] = s[i * 2];
		ring[at * 2 + 1] = s[i * 2 + 1];
	}
	ring_end += n;
	/* (the speed keeps it from getting this far behind) */
	if (ring_end - pos > RING - GRAIN - 2 * SEEK) {
		pos = ring_end - (RING - GRAIN - 2 * SEEK);
		last_grain = -1;
	}
}

/* render in slices shorter than a tick to count the ticks */
static void render(int16_t *out, int frames)
{
	for (int done = 0; done < frames; ) {
		int n = frames - done < 64 ? frames - done : 64;
		int o = player->getCurrentOrder();
		int r = player->getCurrentRow();
		int t = player->getCurrentTick();

		if (o != last_order || r != last_row || t != last_tick) {
			ticks++;
			last_order = o;
			last_row = r;
			last_tick = t;
		}
		player->render(out + done * 2, n);
		done += n;
	}
	samples += frames;
}

static void audio_callback(void *, Uint8 *stream, int len)
{
	if (manual) {
		stretch((int16_t *)stream, len / 4);
		return;
	}
	if (!player) {
		SDL_memset(stream, 0, len);
		return;
	}

	/* the position at the start of the buffer about to be heard */
	now_order = player->getCurrentOrder();
	now_row = player->getCurrentRow();
	render((int16_t *)stream, len / 4);	/* stereo 16-bit */
	handed_at = SDL_GetPerformanceCounter();
	handed_end = player->getSamplesRendered();
	handed_frames = len / 4;
}

static void catch_up(void)
{
	static int16_t scratch[2 * 1024];
	long to;

	if (!manual || !player)
		return;
	if (!demo_fast()) {		/* -t's time: play from here */
		SDL_LockAudioDevice(device);
		manual = 0;
		SDL_UnlockAudioDevice(device);
		return;
	}
	to = (long)((double)(demo_clock() - start) * rate /
							demo_clock_freq());
	while (samples < to) {
		int n = to - samples < 1024 ? (int)(to - samples) : 1024;

		render(scratch, n);	/* (the callback leaves player alone) */
		SDL_LockAudioDevice(device);
		ring_write(scratch, n);
		SDL_UnlockAudioDevice(device);
	}
	now_order = player->getCurrentOrder();
	now_row = player->getCurrentRow();
}

/* The modules are in second/main; the parts run from second/<part> or
   deeper (visu/c/scene), so look up from the program and the current
   directory */
static std::string find_module(const char *name)
{
	std::string bases[2];
	char *base = SDL_GetBasePath();

	if (base) {
		bases[0] = base;
		SDL_free(base);
	}
	bases[1] = "./";

	for (const std::string &b : bases) {
		if (b.empty())
			continue;
		std::string up;
		for (int i = 0; i < 5; i++, up += "../") {
			std::string path = b + up + "main/" + name;
			FILE *f = fopen(path.c_str(), "rb");
			if (f) {
				fclose(f);
				return path;
			}
		}
	}
	return "";
}

/* Open the audio device the first time; later tunes reuse it */
static int open_device(void)
{
	SDL_AudioSpec want, have;

	if (device)
		return 0;

	if (SDL_InitSubSystem(SDL_INIT_AUDIO) < 0) {
		fprintf(stderr, "music: %s\n", SDL_GetError());
		return -1;
	}

	SDL_zero(want);
	want.freq = 44100;
	want.format = AUDIO_S16SYS;
	want.channels = 2;
	want.samples = 512;
	want.callback = audio_callback;
	device = SDL_OpenAudioDevice(NULL, 0, &want, &have, 0);
	if (!device) {
		fprintf(stderr, "music: %s\n", SDL_GetError());
		return -1;
	}
	rate = have.freq;
	return 0;
}

int music_play(const char *name, int order, int row)
{
	std::string path = find_module(name);
	xm::XMPlayer *p, *old;

	if (path.empty()) {
		fprintf(stderr, "music: can't find main/%s\n", name);
		return -1;
	}
	if (open_device() < 0)
		return -1;
	catch_up();			/* (the old tune up to now, for the WAV) */

	p = new xm::XMPlayer();
	p->setMixerFrequency(rate);
	if (!p->loadModule(path.c_str())) {
		fprintf(stderr, "music: can't load %s\n", path.c_str());
		delete p;
		return -1;
	}
	p->reset();
	for (int c = 0; c < p->getNumChannels() && c < 32; c++)
		p->setChannelMuted(c, muted >> c & 1);
	if (!p->seek(order, row))
		fprintf(stderr, "music: %s has no order %d row %d\n",
							name, order, row);
	p->play();

	/* switch tunes between callbacks */
	SDL_LockAudioDevice(device);
	old = player;
	player = p;
	tune = name;
	handed_at = 0;
	now_order = p->getCurrentOrder();
	now_row = p->getCurrentRow();
	ticks = 0;
	samples = 0;
	last_order = last_row = last_tick = -1;
	SDL_UnlockAudioDevice(device);
	delete old;

	/* fast, the stretcher carries on from the old tune into this one */
	SDL_LockAudioDevice(device);
	if (demo_fast() && !manual)
		reset_stretch();
	manual = demo_fast();
	SDL_UnlockAudioDevice(device);
	start = demo_clock();
	SDL_PauseAudioDevice(device, 0);
	return 0;
}

void music_open(void)
{
	if (open_device() == 0)
		SDL_PauseAudioDevice(device, 0);
}

void music_go_fast(void)
{
	if (!device || !player || manual)
		return;
	SDL_LockAudioDevice(device);
	reset_stretch();
	manual = 1;
	/* (catch_up renders from what the callback rendered) */
	start = demo_clock() - (Uint64)((double)samples *
					demo_clock_freq() / rate);
	SDL_UnlockAudioDevice(device);
}

void music_update(void)
{
	if (device)
		catch_up();
}

void music_position(int *order, int *row)
{
	if (!device) {
		*order = *row = 0;
		return;
	}
	catch_up();
	SDL_LockAudioDevice(device);
	*order = now_order;
	*row = now_row;
	SDL_UnlockAudioDevice(device);
}

int music_order_entry(int order)
{
	const xm::XMModule *m = player ? player->getModule() : NULL;

	if (!m || order < 0 || order >= m->getSongLength())
		return -1;
	return m->getPatternOrderTable()[order];
}

long music_samples(void)
{
	long s;

	if (!device)
		return 0;
	catch_up();
	SDL_LockAudioDevice(device);
	s = samples;
	SDL_UnlockAudioDevice(device);
	return s;
}

long music_ticks(void)
{
	long t;

	if (!device)
		return 0;
	catch_up();
	SDL_LockAudioDevice(device);
	t = ticks;
	SDL_UnlockAudioDevice(device);
	return t;
}

int music_rate(void)
{
	return rate;
}

void music_toggle_mute(int channel)
{
	if (channel < 0 || channel >= 32)
		return;
	muted ^= 1u << channel;
	if (!device)
		return;
	SDL_LockAudioDevice(device);
	if (player)
		player->setChannelMuted(channel, muted >> channel & 1);
	SDL_UnlockAudioDevice(device);
}

const xm::XMPlayer *music_lock_player(const char **name)
{
	*name = tune.c_str();
	if (!device)
		return NULL;
	catch_up();
	SDL_LockAudioDevice(device);
	return player;
}

void music_unlock_player(void)
{
	if (device)
		SDL_UnlockAudioDevice(device);
}

/* The buffer last handed over starts playing then (as near as we can tell),
   so go through it on the wall clock; while fast (stretched from the ring)
   it's taken as heard when rendered */
uint64_t music_heard_sample(void)
{
	uint64_t end = player->getSamplesRendered();
	double secs;
	int64_t heard;

	if (manual || !handed_at || handed_end != end)
		return end;
	secs = (double)(SDL_GetPerformanceCounter() - handed_at) /
						SDL_GetPerformanceFrequency();
	heard = (int64_t)end - handed_frames + (int64_t)(secs * rate);
	if (heard > (int64_t)end)
		heard = end;
	return heard < 0 ? 0 : heard;
}
