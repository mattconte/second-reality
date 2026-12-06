#!/usr/bin/env python3
# fastmusic.py movie.mp4 timelog music.wav
#
# For record.sh -u: puts the music to a movie of a fast run. The run plays
# the demo faster than real time, and unevenly (each part as fast as it
# draws); second wrote the music it rendered silently on the demo clock
# (music.wav, SR_MUSICWAV) and each frame's wall and demo times (timelog,
# SR_TIMELOG, wall time from the movie's start). The music is stretched
# with rubberband to that map, its pitch kept, and replaces the movie's
# (silent) sound. Needs rubberband and ffmpeg (Homebrew).

import os
import subprocess
import sys
import tempfile
import wave


def main():
	movie, log, music = sys.argv[1:4]
	with wave.open(music) as w:
		rate, length = w.getframerate(), w.getnframes()
	duration = float(subprocess.check_output(['ffprobe', '-v', 'error',
		'-show_entries', 'format=duration', '-of', 'csv=p=0', movie]))

	# the map from the first frame (the music starts with it, delayed to
	# there: rubberband skips stretches of a few samples), a point at most
	# every 20 ms of the movie and 2048 samples of music, both rising
	times = [tuple(float(v) for v in line.split()) for line in open(log)]
	delay = int(times[0][0] * rate)
	points = [(0, 0)]
	for wall, demo in times:
		src, dst = int(demo * rate), int(wall * rate) - delay
		if src >= length:
			break
		if src >= points[-1][0] + 2048 and dst >= points[-1][1] + rate // 50:
			points.append((src, dst))
	end = int(duration * rate) - delay
	if length > points[-1][0] and end > points[-1][1]:
		points.append((length, end))

	with tempfile.TemporaryDirectory() as tmp:
		tmap = os.path.join(tmp, 'map.txt')
		with open(tmap, 'w') as f:
			for src, dst in points:
				f.write('%d %d\n' % (src, dst))
		fast = os.path.join(tmp, 'music.wav')
		subprocess.run(['rubberband', '-q', '-3', '-M', tmap,
			'-D', '%.6f' % (points[-1][1] / rate), music, fast],
			check=True)
		out = os.path.join(tmp, 'movie.mp4')
		subprocess.run(['ffmpeg', '-v', 'error', '-y', '-i', movie,
			'-i', fast, '-map', '0:v', '-map', '1:a', '-c:v', 'copy',
			'-c:a', 'aac', '-b:a', '192k',
			'-af', 'adelay=%d:all=1,apad' % (delay * 1000 // rate), '-shortest',
			'-movflags', '+faststart', out], check=True)
		os.replace(out, movie)
	print('fastmusic: %d s of music in %.1f s' % (length // rate, duration))


main()
