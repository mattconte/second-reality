#!/bin/sh
# Record the demo to a movie on the Desktop for YouTube:
#   sh record.sh [second's options and part]
# Plays the demo in its window (the arrow keys skip parts, Esc ends it) and
# records the window and the sound until it exits, with screcord (the
# depot's screcord/, beside second/; made here when its source changes).
# With -u the music plays sped up to follow the run, recorded as it plays.
# Build second first (make, or build rel).
set -e
here=$(cd "$(dirname "$0")" && pwd)
bin="$here/../screcord/screcord"

if [ ! -x "$here/second" ]; then
	echo "record.sh: build second first (make, or build rel)" >&2
	exit 1
fi
if [ ! -f "$here/../screcord/Makefile" ]; then
	echo "record.sh: needs screcord beside second" >&2
	exit 1
fi
make -s -C "$here/../screcord" 2>&1 | grep 'error:' >&2 || true
[ -x "$bin" ] || { echo "record.sh: can't build screcord" >&2; exit 1; }
movie="$HOME/Desktop/Second Reality $(date +%Y-%m-%d\ %H.%M.%S).mp4"

exec "$bin" "$movie" "$here/second" "$@"
