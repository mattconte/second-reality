/*
 * The music overlay (O in any part, from common/sdl.c), for debugging the
 * music: what claudemod's replayer is doing, drawn over the picture.
 *
 *   the part (the window title), the demo's time, the keys
 *   the module file and name, the time and player ticks (DIS's music
 *     frames) since the tune started
 *   order, pattern, row, tick, speed, tempo
 *   the order list around the order playing, +++ markers and all
 *   a column per channel: muted or not, a scope and VU meter of what it's
 *     putting out (after its volume, before panning), its sample, note,
 *     instrument, volume, panning and frequency
 *   the pattern's rows around the row playing, in the channels' columns,
 *     in Scream Tracker's notation (as claudemod shows them)
 *
 * While it's up, 1-9 mute and unmute channels (sdl.c).
 *
 * The position is the replayer's, a mixing buffer (12 ms) ahead of what's
 * heard; the scopes end at the sample being heard. Legacy GL, drawn with the
 * 5x7 font (font5x7.h) at the largest whole scale that fits, the GL state
 * put back as it was.
 */

#include <SDL.h>
#include <math.h>
#include <stdio.h>
#include <string.h>
#include <algorithm>
#include "glplat.h"
#include "xmplayer.h"
#include "font5x7.h"
#include "graphics.h"
#include "music.h"
#include "music_player.h"

namespace {

const int CW = FONT5X7_WIDTH + 1;	/* character advance */
const int LH = FONT5X7_HEIGHT + 3;	/* line height */
const int MARGIN = 6;
const int ROW_CHARS = 4;		/* the row numbers' column */
const int COL_CHARS = 15;		/* a channel's: "C-4 01 40 D0F" and a gap */
const int CELL_W = (COL_CHARS - 2) * CW;
const int SCOPE_H = 32;
const int VU_H = 4;
const int PATTERN_ROWS = 17;		/* odd: the row playing in the middle */
const int MAX_CHANNELS = 32;

const int SCOPE_SAMPLES = 1024;		/* 23 ms at 44.1 kHz */
const int VU_SAMPLES = 512;		/* the scope's last 12 ms */
const double VU_HALF_LIFE = 0.1;	/* seconds */

/* What's drawn, copied from the replayer while the audio is locked out */
struct ChannelView {
	xm::Channel ch;
	bool muted;
	int instrument;			/* number, 0 for none */
	int16_t scope[SCOPE_SAMPLES];
};

struct View {
	const xm::XMModule *module;	/* valid until the next music_play */
	const char *file;
	int order, pattern, row, tick, speed, tempo;
	int channels;
	ChannelView ch[MAX_CHANNELS];
};

View view;
float vu[MAX_CHANNELS];
Uint64 vu_time;
GLuint atlas;

/* Drawing: drawable pixels, top left origin, scale u font pixels a pixel */
int u;

const unsigned char YELLOW[] = { 255, 220, 100 };
const unsigned char WHITE[] = { 230, 230, 230 };
const unsigned char LABEL[] = { 120, 160, 200 };
const unsigned char DIM[] = { 100, 100, 100 };
const unsigned char RED[] = { 255, 90, 90 };

void rect(int x, int y, int w, int h, int r, int g, int b, int a)
{
	glDisable(GL_TEXTURE_2D);
	glColor4ub(r, g, b, a);
	glBegin(GL_QUADS);
	glVertex2i(x, y);
	glVertex2i(x + w, y);
	glVertex2i(x + w, y + h);
	glVertex2i(x, y + h);
	glEnd();
}

/* The glyphs in a row, white, in the alpha of an atlas texture (made again
   if a part has deleted it) */
void make_atlas()
{
	static unsigned char pixels[FONT5X7_HEIGHT][FONT5X7_COUNT * CW];

	if (atlas && glIsTexture(atlas))
		return;
	for (int i = 0; i < FONT5X7_COUNT; i++)
		for (int y = 0; y < FONT5X7_HEIGHT; y++)
			for (int x = 0; x < FONT5X7_WIDTH; x++)
				pixels[y][i * CW + x] = font5x7_glyphs[i][y] &
					(0x10 >> x) ? 255 : 0;

	glGenTextures(1, &atlas);
	glBindTexture(GL_TEXTURE_2D, atlas);
	glPushClientAttrib(GL_CLIENT_PIXEL_STORE_BIT);
	glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
	glPixelStorei(GL_UNPACK_ROW_LENGTH, 0);
	glPixelStorei(GL_UNPACK_SKIP_ROWS, 0);
	glPixelStorei(GL_UNPACK_SKIP_PIXELS, 0);
	glTexImage2D(GL_TEXTURE_2D, 0, GL_ALPHA, FONT5X7_COUNT * CW,
		FONT5X7_HEIGHT, 0, GL_ALPHA, GL_UNSIGNED_BYTE, pixels);
	glPopClientAttrib();
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
}

/* Text at x, y; returns where it ends */
int text(int x, int y, const char *s, const unsigned char *c)
{
	const float tw = FONT5X7_COUNT * CW;

	glEnable(GL_TEXTURE_2D);
	glBindTexture(GL_TEXTURE_2D, atlas);
	glColor4ub(c[0], c[1], c[2], 255);
	glBegin(GL_QUADS);
	for (; *s; s++, x += CW * u) {
		int i = (unsigned char)*s - FONT5X7_FIRST;

		if (i <= 0 || i >= FONT5X7_COUNT)
			continue;
		float s0 = i * CW / tw, s1 = (i * CW + FONT5X7_WIDTH) / tw;
		int w = FONT5X7_WIDTH * u, h = FONT5X7_HEIGHT * u;

		glTexCoord2f(s0, 0);
		glVertex2i(x, y);
		glTexCoord2f(s1, 0);
		glVertex2i(x + w, y);
		glTexCoord2f(s1, 1);
		glVertex2i(x + w, y + h);
		glTexCoord2f(s0, 1);
		glVertex2i(x, y + h);
	}
	glEnd();
	return x;
}

/* The pattern cells as claudemod (main.cpp) shows S3Ms: note, instrument,
   volume column (decimal), effect (Scream Tracker's command letter) */
void note_name(uint8_t note, char *buf)
{
	static const char *names[] = { "C-", "C#", "D-", "D#", "E-", "F-",
		"F#", "G-", "G#", "A-", "A#", "B-" };

	if (note == 0)
		strcpy(buf, "---");
	else if (note == 97)
		strcpy(buf, "^^^");		/* note cut */
	else
		snprintf(buf, 4, "%s%d", names[(note - 1) % 12],
							(note - 1) / 12 % 10);
}

void cell_text(const xm::Note &n, xm::ModuleFormat format, char *buf)
{
	char note[4], inst[3], vol[3], fx[4];

	note_name(n.note, note);
	if (n.instrument)
		snprintf(inst, sizeof inst, "%02d", n.instrument % 100);
	else
		strcpy(inst, "..");
	if (n.volumeCmd >= 0x10 && n.volumeCmd <= 0x50)
		snprintf(vol, sizeof vol, format == xm::ModuleFormat::S3M ?
					"%02d" : "%02X", n.volumeCmd - 0x10);
	else
		strcpy(vol, "..");
	if (format == xm::ModuleFormat::S3M)
		if (n.effectType)
			snprintf(fx, sizeof fx, "%c%02X",
				'A' + n.effectType - 1, n.effectParam);
		else
			strcpy(fx, "...");
	else
		snprintf(fx, sizeof fx, "%c%02X", n.effectType < 10 ?
			'0' + n.effectType : 'A' + n.effectType - 10,
			n.effectParam);
	snprintf(buf, 16, "%s %s %s %s", note, inst, vol, fx);
}

/* Copy what's drawn from the replayer; false if there's no music */
bool snapshot()
{
	const xm::XMPlayer *p = music_lock_player(&view.file);
	const xm::XMModule *m = p ? p->getModule() : NULL;

	view.module = m;
	if (!m) {
		music_unlock_player();
		return false;
	}
	view.order = p->getCurrentOrder();
	view.pattern = p->getCurrentPattern();
	view.row = p->getCurrentRow();
	view.tick = p->getCurrentTick();
	view.speed = p->getTempo();
	view.tempo = p->getBpm();
	view.channels = std::min(p->getNumChannels(), MAX_CHANNELS);

	const uint64_t heard = music_heard_sample();
	const int size = p->getWaveformSize();
	const xm::Instrument *first = m->getInstrument(1);

	for (int c = 0; c < view.channels; c++) {
		ChannelView &v = view.ch[c];
		const int16_t *w = p->getChannelWaveform(c);

		v.ch = *p->getChannel(c);
		v.muted = p->isChannelMuted(c);
		v.instrument = v.ch.instrument && first ?
					(int)(v.ch.instrument - first) + 1 : 0;
		for (int i = 0; i < SCOPE_SAMPLES; i++) {
			int64_t n = (int64_t)heard - SCOPE_SAMPLES + i;

			v.scope[i] = n < 0 ? 0 : w[n & (size - 1)];
		}
	}
	music_unlock_player();
	return true;
}

void draw_scope(int x, int y, const ChannelView &v)
{
	const int w = CELL_W * u, h = SCOPE_H * u;

	rect(x, y, w, h, 10, 10, 24, 230);
	rect(x, y + h / 2, w, u, 40, 40, 56, 255);
	if (v.muted)
		glColor4ub(0, 100, 127, 255);
	else
		glColor4ub(0, 200, 255, 255);
	glLineWidth(u);
	glBegin(GL_LINE_STRIP);
	for (int i = 0; i < SCOPE_SAMPLES; i++)
		glVertex2f(x + (float)i * w / (SCOPE_SAMPLES - 1),
			y + h / 2.0f - v.scope[i] * (h - u) / 65536.0f);
	glEnd();
}

/* Peak of the scope's last VU_SAMPLES, falling back by a half-life */
void draw_vu(int x, int y, int c, double release)
{
	const ChannelView &v = view.ch[c];
	const int segments = CELL_W / 3;
	int peak = 0;

	if (!v.muted)
		for (int i = SCOPE_SAMPLES - VU_SAMPLES; i < SCOPE_SAMPLES; i++)
			peak = std::max(peak, abs(v.scope[i]));
	vu[c] = std::max(peak / 32768.0f, (float)(vu[c] * release));

	const int lit = (int)(std::min(vu[c], 1.0f) * segments + 0.5f);

	for (int i = 0; i < segments; i++) {
		const float at = (float)i / segments;
		const int sx = x + i * 3 * u;

		if (i >= lit)
			rect(sx, y, 2 * u, VU_H * u, 30, 30, 44, 255);
		else if (at < 0.6f)
			rect(sx, y, 2 * u, VU_H * u, 0, 230, 0, 255);
		else if (at < 0.85f)
			rect(sx, y, 2 * u, VU_H * u, 240, 220, 0, 255);
		else
			rect(sx, y, 2 * u, VU_H * u, 255, 40, 20, 255);
	}
}

void draw_channel(int x, int y, int c, double release)
{
	const ChannelView &v = view.ch[c];
	const xm::Channel &ch = v.ch;
	const bool sounding = ch.noteActive && ch.finalVolume > 0 &&
								!v.muted;
	const unsigned char *color = sounding ? WHITE : DIM;
	char buf[40], note[4];

	snprintf(buf, sizeof buf, "CH%d", c + 1);
	int end = text(x, y, buf, LABEL);
	if (v.muted)
		text(end + CW * u, y, "MUTED", RED);
	if (sounding)
		rect(x + (CELL_W - FONT5X7_WIDTH) * u, y, FONT5X7_WIDTH * u,
				FONT5X7_HEIGHT * u, 255, 220, 0, 255);
	y += LH * u;

	draw_scope(x, y, v);
	y += (SCOPE_H + 2) * u;
	draw_vu(x, y, c, release);
	y += (VU_H + 3) * u;

	const char *name = ch.sample && ch.sample->name[0] ?
		ch.sample->name : ch.instrument ? ch.instrument->name : "";
	snprintf(buf, sizeof buf, "%-.13s", name);
	text(x, y, buf, color);
	y += LH * u;

	note_name(ch.note, note);
	snprintf(buf, sizeof buf, "%s %02d v%02d", note, v.instrument % 100,
							ch.finalVolume);
	text(x, y, buf, color);
	y += LH * u;

	if (ch.noteActive)
		snprintf(buf, sizeof buf, "p%03d %5uHz", ch.finalPanning,
			(unsigned)((uint64_t)ch.sampleInc * music_rate() >> 16));
	else
		snprintf(buf, sizeof buf, "p%03d", ch.finalPanning);
	text(x, y, buf, color);
}

void draw_pattern(int x, int y, int width)
{
	const xm::Pattern *pat = view.module->getPattern(view.pattern);
	const xm::ModuleFormat format = view.module->getFormat();
	const int nch = view.module->getNumChannels();

	if (!pat)
		return;
	for (int c = 1; c < view.channels; c++)
		rect(x + ((ROW_CHARS + c * COL_CHARS) * CW - CW) * u - u / 2,
			y - 2 * u, u, PATTERN_ROWS * LH * u, 50, 60, 80, 255);
	for (int i = 0; i < PATTERN_ROWS; i++, y += LH * u) {
		const int r = view.row - PATTERN_ROWS / 2 + i;
		const bool now = r == view.row;
		char buf[16];

		if (r < 0 || r >= pat->numRows)
			continue;
		if (now)
			rect(x - 2 * u, y - 2 * u, width + 4 * u, LH * u,
							40, 60, 90, 255);
		snprintf(buf, sizeof buf, "%3d", r);
		text(x, y, buf, now ? WHITE : (r % 16 ? DIM : LABEL));

		for (int c = 0; c < view.channels && c < nch; c++) {
			const xm::Note &n = pat->data[r * nch + c];
			unsigned char col[3];

			cell_text(n, format, buf);
			if (view.ch[c].muted)
				memset(col, 80, 3);
			else if (n.note)
				col[0] = 200, col[1] = 255, col[2] = 200;
			else if (n.instrument || n.effectType || n.volumeCmd)
				col[0] = 220, col[1] = 220, col[2] = 255;
			else
				memset(col, 100, 3);
			if (now)
				for (int k = 0; k < 3; k++)
					col[k] = (col[k] * 3 + 255) / 4;
			text(x + (ROW_CHARS + c * COL_CHARS) * CW * u, y, buf,
									col);
		}
	}
}

/* The order list from a few back: index:pattern, +++ and --- (end) */
void draw_orders(int x, int y, int chars)
{
	const int len = view.module->getSongLength();
	const uint8_t *orders = view.module->getPatternOrderTable();
	const int per = 8;			/* "[23:+++]" */
	const int count = std::max(1, chars / per);
	int from = std::max(0, std::min(view.order - count / 3, len - count));

	x = text(x, y, "order:pattern ", LABEL);
	for (int o = from; o < len && o < from + count; o++) {
		char buf[16], pat[4];
		const bool now = o == view.order;

		if (orders[o] == 254)
			strcpy(pat, "+++");
		else if (orders[o] == 255)
			strcpy(pat, "---");
		else
			snprintf(pat, sizeof pat, "%d", orders[o]);
		snprintf(buf, sizeof buf, now ? "[%d:%s]" : " %d:%s ", o, pat);
		text(x, y, buf, now ? YELLOW :
				orders[o] == 254 ? LABEL : WHITE);
		x += per * CW * u;
	}
}

} // namespace

extern "C" int music_overlay_draw(int dw, int dh, const char *title)
{
	/* (these lock the audio themselves) */
	const double secs = music_rate() ?
			(double)music_samples() / music_rate() : 0;
	const long frames = music_ticks();
	char l1[200], l2[200], l3[200];

	if (!snapshot())
		return -1;
	if (dw <= 0 || dh <= 0)		/* (asking if there's music) */
		return 0;

	snprintf(l1, sizeof l1, "%s   demo %.2f s", title ? title : "",
							demo_ticks() / 1000.0);
	snprintf(l2, sizeof l2, "%s  \"%s\"   %.2f s  mframe %ld", view.file,
			view.module->getModuleName(), secs, frames);
	snprintf(l3, sizeof l3, "order %d/%d  pattern %d  row %d  tick %d  "
		"speed %d  tempo %d", view.order, view.module->getSongLength(),
		view.pattern, view.row, view.tick, view.speed, view.tempo);
	char keys[40];
	snprintf(keys, sizeof keys, "O hides  1-%d mute",
					std::min(view.channels, 9));

	/* the size in font pixels, then the scale that fits */
	const int chars = std::max({ ROW_CHARS + view.channels * COL_CHARS - 2,
		(int)(strlen(l1) + 2 + strlen(keys)), (int)strlen(l2),
		(int)strlen(l3) });
	const int channel_h = LH + SCOPE_H + 2 + VU_H + 3 + 3 * LH;
	const int pw = chars * CW + 2 * MARGIN;
	const int ph = 4 * LH + 4 + channel_h + 4 + PATTERN_ROWS * LH +
								2 * MARGIN;

	u = std::max(1, std::min((dw - 16) / pw, (dh - 16) / ph));

	/* VU release since the last frame drawn (wall clock) */
	const Uint64 now = SDL_GetPerformanceCounter();
	const double dt = vu_time ? (double)(now - vu_time) /
					SDL_GetPerformanceFrequency() : 0;
	const double release = pow(0.5, dt / VU_HALF_LIFE);
	vu_time = now;

	/* 2D over the window, the parts' GL state saved */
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
	glDisable(GL_LINE_SMOOTH);
	glDisable(GL_LINE_STIPPLE);
	glPolygonMode(GL_FRONT_AND_BACK, GL_FILL);
	glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
	glEnable(GL_BLEND);
	glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
	glTexEnvi(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_MODULATE);
	make_atlas();

	const int x0 = 8 + MARGIN * u, y0 = 8 + MARGIN * u;
	const int width = chars * CW * u;
	int y = y0;

	rect(8, 8, pw * u, ph * u, 4, 6, 14, 215);

	text(x0, y, l1, YELLOW);
	text(x0 + width - (int)strlen(keys) * CW * u, y, keys, DIM);
	y += LH * u;
	text(x0, y, l2, LABEL);
	y += LH * u;
	text(x0, y, l3, WHITE);
	y += LH * u;
	draw_orders(x0, y, chars - 14);
	y += (LH + 4) * u;

	for (int c = 0; c < view.channels; c++)
		draw_channel(x0 + (ROW_CHARS + c * COL_CHARS) * CW * u, y, c,
								release);
	y += (channel_h + 4) * u;
	rect(x0, y - 4 * u, width, u, 60, 80, 100, 255);
	draw_pattern(x0, y + 2 * u, width);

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
	return 0;
}
