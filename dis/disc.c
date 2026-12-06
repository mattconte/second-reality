/*
 * DIS - C interface, Large memory model
 */

#include <stdio.h>
#include <stdlib.h>
#include <SDL.h>
#include "dis.h"
#include "graphics.h"
#include "music.h"

static int exitflag = 0;	/* 1=exit key pressed */
static int indemoflag = 0;	/* 1=inside the great big ultra cool demo */
static int passmuscode = 0;
//static int forcebreak;

static char msgarea0[64];
static char msgarea1[64];
static char msgarea2[64];
static char msgarea3[64];


/* 1 when dis_music started the music; the music calls return 0 without
   it, as when a part ran from DOS instead of inside the demo */
static int musicon = 0;

/* 1 when second (demo.c) runs the parts in one program, like U2.EXE did */
static int demomode = 0;

static void checkkeys()
{
	/* parts busy-wait on dis_exit() and the music calls, sometimes before
	   they open their window; keep events flowing (Esc quits) */
	poll_event();
	demo_delay(1);
}

/**
 * Not in the original DIS: there, the demo played the music and the parts
 * only synced to it. Run alone, a part starts the tune (0: Skaven's
 * demo_music0.s3m, 1: Purple Motion's demo_music1.s3m) at the order and
 * row where it starts in the demo.
 */
void dis_music(int tune, int order, int row)
{
	/* in the demo, the demo plays the music */
	if (!demomode)
		dis_demomusic(tune, order, row);
}

int dis_demomusic(int tune, int order, int row)
{
	const char *name = tune ? "demo_music1.s3m" : "demo_music0.s3m";

	musicon = music_play(name, order, row) == 0;
	return musicon;
}

/* 1 when the part doesn't follow the one before it (dis_alone) */
static int alone = 0;

void dis_demo(void)
{
	demomode = 1;
	indemoflag = 1;
}

void dis_alone(int a)
{
	alone = a;
	indemoflag = demomode && !alone;
}

/**
 * entry: -
 *  exit: AX=version
 * descr: -
 */
int dis_version()
{
	indemoflag = demomode && !alone;
	passmuscode = 0;
	exitflag = 0;

	return 0x0100;
}

/**
 * entry: -
 *  exit: -
 * descr: Waits for border start
 */
int dis_waitb()
{
	/* DIS waited for the next vertical retrace, 70 Hz, and returned the
	   frames since the last call; parts step their animation per call */
	static Uint64 next;
	Uint64 period = demo_clock_freq() / 70;
	Uint64 now = demo_clock();
	int frames;

	/* the first call, or after a long pause (loading): start afresh */
	if (!next || now > next + period * 35)
		next = now + period;
	if (now < next) {
		demo_wait_until(next);
		now = demo_clock();
	}
	frames = 1 + (int)((now - next) / period);
	next += frames * period;
	return frames;
}

#if 0
public _dis_waitb ;int _dis_waitb(void)
_dis_waitb PROC FAR
	mov	bx,1
	int	0fch
	ret
_dis_waitb ENDP
#endif
		
/**
 *
 */
void dis_partstart()
{
	if (dis_version() == 0) {
		fprintf(stderr, "ERROR: DIS not loaded.\n");
		exit(3);
	}
}

/**
 * entry: -
 *  exit: AX=return
 * descr: returns 1 if part should exit.
 */
int dis_exit()
{
	checkkeys();
	return exitflag;
}

/**
 * entry: -
 *  exit: AX=return
 * descr: returns 1 if inside demo (and not testing from dos)
 */
int dis_indemo()
{
	return indemoflag;
}

/**
 * entry: AX=area desired (0..3)
 *  exit: DX:AX=pointer to msgarea
 * descr: returns a pointer to interpart communications area.
 *        There is ONLY 64 bytes of space in the area, DON'T OVERFLOW IT :-)
 */
void *dis_msgarea(int num)
{
	switch (num) {
	case 1:
		return msgarea1;
	case 2:
		return msgarea2;
	case 3:
		return msgarea3;
	default:
		return msgarea0;
	}
}

/**
 * entry: AX=code you want (are waiting for)
 *  exit: AX=current code,BX=row
 */
int dis_muscode(int code)
{
	return 0;
}

#if 0
public _dis_muscode ;int _dis_muscode(void)
_dis_muscode PROC FAR
	push	bp
	mov	bp,sp
	mov	ax,[bp+6]
	mov	bx,6
	int	0fch
	pop	bp
	ret
_dis_muscode ENDP
#endif

/* What U2A and U2E read with int 0fch bx=6: the order (cx) and row (bx) */
int dis_muspos(int *order, int *row)
{
	*order = *row = 0;
	demo_spin();
	if (!musicon)
		return 0;
	music_position(order, row);
	return 1;
}

/*
 * STMIK's np_zplus: whether a +++ marker in the order list follows the
 * current order (1, "plus coming"), precedes it (2) or both (3).
 */
static int zplus(int order)
{
	int z = 0;

	if (music_order_entry(order + 1) == 254)
		z |= 1;
	if (music_order_entry(order - 1) == 254)
		z |= 2;
	return z;
}

/*
 * As DIS's muscode: -32 away from a +++ marker; over the last 32 rows of the
 * order before one, row - 64 (-32..-1); over the first 32 rows after one,
 * the row (0..31).
 */
int dis_musplus()
{
	int order, row, plus;

	checkkeys();
	if (!musicon)
		return 0;

	music_position(&order, &row);
	switch (zplus(order)) {
	case 0:
		return -32;
	case 1:
		plus = row - 64;
		return plus < -32 ? -32 : plus;
	case 3:
		if (row > 32) {
			plus = row - 64;
			return plus < -32 ? -32 : plus;
		}
		/* fall through */
	default:
		return row < 32 ? row : -32;
	}
}

#if 0
public _dis_musplus ;int _dis_musplus(void)
_dis_musplus PROC FAR
	push	bp
	mov	bp,sp
	mov	ax,[bp+6]
	mov	bx,6
	int	0fch
	mov	ax,dx
	pop	bp
	ret
_dis_musplus ENDP
#endif

int dis_musrow()
{
	int order, row;

	demo_spin();
	if (!musicon)
		return 0;
	music_position(&order, &row);
	return row;
}

#if 0
public _dis_musrow ;int _dis_musrow(void)
_dis_musrow PROC FAR
	push	bp
	mov	bp,sp
	mov	bx,6
	int	0fch
	mov	ax,bx
	pop	bp
	ret
_dis_musrow ENDP
#endif

/**
 * entry: AX=number of copper interrupt to capture:
 *                0=after display start (about scan line 25)
 *                1=just before retrace (AVOID USING THIS IF POSSIBLE)
 *                2=in the retrace
 *        DX:CX=far pointer to routine (0:0=remove routine)
 *        The routine pointed to must end in a RETF. It must save any
 *        386 registers it uses (including FS/GS)
 *  exit: -
 * descr: sets the specified copper interrupt to call the specified routine.
 *        IMPORTANT: The part must reset the copper int before it exits!
 */
void dis_setcopper(int routine_number, void (*routine)(void))
{
}

#if 0
public _dis_setcopper ;void _dis_copper(int routine_number,void *routine)
_dis_setcopper PROC FAR
	push	bp
	mov	bp,sp
	mov	ax,[bp+6]
	mov	cx,[bp+8]
	mov	dx,[bp+10]
	mov	bx,7
	int	0fch
	pop	bp
	ret
_dis_setcopper ENDP
#endif

/**
 *
 */
/* STMIK's np_zframe, which parts set and read: the player's frames, as
   Scream Tracker calls ticks (52 Hz in Purple Motion's tune), not 70 Hz
   retraces; techno's timings (music frame 925, 2520) only add up so */
static int mframe_base;
static long mframe_ticks;

void dis_setmframe(int frame)
{
	mframe_base = frame;
	mframe_ticks = music_ticks();
}
		
#if 0
public _dis_setmframe ;void _dis_setmframe(int frame)
_dis_setmframe PROC FAR
	push	bp
	mov	bp,sp
	mov	dx,[bp+6]
	mov	ax,1
	mov	bx,9
	int	0fch
	pop	bp
	ret
_dis_setmframe ENDP
#endif
		
/**
 *
 */
int dis_getmframe()
{
	demo_spin();
	if (!musicon)
		return 0;
	return mframe_base + (int)(music_ticks() - mframe_ticks);
}

#if 0
public _dis_getmframe ;void _dis_getmframe(void)
_dis_getmframe PROC FAR
	push	bp
	mov	bp,sp
	xor	ax,ax
	mov	bx,9
	int	0fch
	pop	bp
	ret
_dis_getmframe ENDP
#endif

static const int ordersync1[] = {	// startpart
	0x0000, 0,
	0x0200, 1,
	0x0300, 2,
	0x032f, 3,
	0x042f, 4,
	0x052f, 5,
	0x062f, 6,
	0x072f, 7,
	0x082f, 8,
	0x0900, 9,
	0x0d00, 10,
	0x3d00, 1,
	0x3f00, 2,
	0x4100, 3,
	0x4200, 4
};

/**
 * 
 */
int dis_sync()
{
	int order, row, pos, i;
	const int n = sizeof ordersync1 / sizeof ordersync1[0] / 2;

	demo_spin();
	if (!musicon)
		return 0;

	/* the part of the last entry before the position */
	music_position(&order, &row);
	pos = order << 8 | row;
	for (i = 0; i < n; i++) {
		if (pos <= ordersync1[i * 2])
			return i > 0 ? ordersync1[i * 2 - 1] : 0;
	}
	return ordersync1[n * 2 - 1];
}

