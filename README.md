# Second Reality

Second Reality (Future Crew, 1993), the whole demo, on macOS.

This began as [cmatsuoka/sr-port](https://github.com/cmatsuoka/sr-port),
which ported some of the effects to C and OpenGL ES 2.0. The parts it lacked
are ported from the original source, released at
<https://github.com/mtuomi/SecondReality> and kept in `original/`. They run
on `common/vga.c`, which emulates the VGA the parts programmed directly.

## Building

You need the Xcode command line tools and SDL2, either from Homebrew
(`brew install sdl2`) or as `SDL2.framework` in `/Library/Frameworks`.
Then:

    make

This builds `second`, the whole demo, and each part as a separate program
in its own directory. The first build downloads `stb_image.h`. To use a
copy you already have, set `STB_DIR=<directory>`.

### Music

The demo's music (`main/demo_music0.s3m` by Skaven, `demo_music1.s3m` by
Purple Motion) is played by [claudemod](https://github.com/mattconte/claudemod)'s
replayer. Clone it beside this repository and `make` finds it:

    git clone https://github.com/mattconte/claudemod.git ../claudemod

or set `CLAUDEMOD=<its directory>`. Without it the demo runs **silently**:
`common/music_stub.c` reads the modules and keeps their time, so the parts
still sync to where the music would be.

Run fast (`-u`, or holding Space), the music is sped up to follow the demo
with its pitch kept by [fastsound](https://github.com/mattconte/fastsound).
`make` uses a clone beside this repository (`../fastsound`) if there is one,
or else downloads its two source files into `build/` the first time; set
`FASTSOUND=<its src directory>` to use another copy.

## Running

    ./second              the whole demo
    ./second techno       start at a part; a bad name lists them
    cd glenz && ./glenz   a part alone, run from its directory

Options: `-f` for full screen (Cmd+F or Alt+Return toggles it), `-s WxH`
sets the window size (1280x960 by default), `-v` draws the opening (ALKU),
the explosion (PAM), the title (BEGLOGO, and GLENZ closing it), the plasma
cube (PLZCUBE), TECHNO's rings and troll, the screen switching off (PANICEND),
the text over the mountains (MNTSCRL), the sword over the water (RAYSCRL), the
sine wave field (3DSINFLD), the jelly picture (JPLOGO), the end picture
(ENDLOGO), the credits (CRED), the end scroller (ENDSCRL) and the hidden part
(DDSTARS) at the VGA's resolution, as the original did, instead of the
window's. `-u` runs unthrottled: waits are skipped and each frame drawn
counts as 1/70 s, so the whole demo takes about a minute, the music
following it as it plays, time-stretched (pitch kept) to the demo's pace;
`-t SECS` does that for the first SECS seconds, then carries on at
normal speed (`./second -t 40 techno` shows TECHNO 40 seconds
in). With `-p` as well, while unthrottled a frame is shown only once a
60th of a second has passed (the frames between still count): a little
quicker, and the music overlay, which makes showing a frame dearer, costs
next to nothing. Hold Space to run unthrottled until you let go, as
`-u` with `-p` does, to skip ahead to the moment you want to see. Press →
and ← to skip to the next or previous part, and Esc to quit.
O shows the music overlay (with claudemod's replayer), for debugging the
music: the replayer's order, pattern, row and tick, the order list with its
`+++` markers, each channel's scope, VU meter, sample, note, volume, panning
and frequency, and the pattern around the row playing; while it's up, 1 to
9 (and Shift+1 to 9 for the 10th on) mute and unmute channels.
`sh record.sh` records a run to an MP4 on the Desktop, sound and all,
`sh record.sh -u` too, with [screcord](https://github.com/mattconte/screcord)
cloned beside this repository (as `../screcord`).
