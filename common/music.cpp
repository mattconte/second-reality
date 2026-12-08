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

/* Fast (-u, -t), the device stays paused and catch_up renders, silently,
   as far as the demo clock has got since music_play (start) */
static int manual;
static Uint64 start;

/* For record.sh: with SR_MUSICWAV, what's rendered while fast goes to that
   WAV file, each tune where it starts on the demo clock (base, in samples
   from the demo's start), so the music can be put to the movie */
static FILE *wav;
static long base, wav_end;

static void put32(unsigned char *p, unsigned long v)
{
	p[0] = v; p[1] = v >> 8; p[2] = v >> 16; p[3] = v >> 24;
}

static void wav_header(void)
{
	unsigned char h[44] = { 'R', 'I', 'F', 'F', 0, 0, 0, 0, 'W', 'A', 'V',
		'E', 'f', 'm', 't', ' ', 16, 0, 0, 0, 1, 0, 2, 0, 0, 0, 0, 0,
		0, 0, 0, 0, 4, 0, 16, 0, 'd', 'a', 't', 'a' };

	put32(h + 4, 36 + wav_end * 4);
	put32(h + 24, rate);
	put32(h + 28, rate * 4);
	put32(h + 40, wav_end * 4);
	fseek(wav, 0, SEEK_SET);
	fwrite(h, 1, sizeof h, wav);
}

static void close_wav(void)
{
	wav_header();
	fclose(wav);
}

static void wav_write(const int16_t *s, long at, int n)
{
	if (at < 0)
		return;
	fseek(wav, 44 + at * 4, SEEK_SET);
	fwrite(s, 4, n, wav);
	if (at + n > wav_end)
		wav_end = at + n;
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
		manual = 0;
		SDL_PauseAudioDevice(device, 0);
		return;
	}
	to = (long)((double)(demo_clock() - start) * rate /
							demo_clock_freq());
	while (samples < to) {
		long at = base + samples;
		int n = to - samples < 1024 ? (int)(to - samples) : 1024;

		render(scratch, n);
		if (wav)
			wav_write(scratch, at, n);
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
	if (getenv("SR_MUSICWAV") && (wav = fopen(getenv("SR_MUSICWAV"), "wb"))) {
		wav_header();
		atexit(close_wav);
	}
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

	manual = demo_fast();
	start = demo_clock();
	base = (long)((double)demo_ticks() * rate / 1000);
	SDL_PauseAudioDevice(device, manual);
	return 0;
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
   so go through it on the wall clock; rendered silently while fast, it's
   all "heard" at once */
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
