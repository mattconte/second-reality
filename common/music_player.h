#ifndef U2_MUSIC_PLAYER_H_
#define U2_MUSIC_PLAYER_H_

/*
 * Between music.cpp and music_overlay.cpp (C++ only): the replayer, for the
 * overlay to read.
 */

#include <stdint.h>

namespace xm { class XMPlayer; }

/* Lock out the audio callback and return the replayer (NULL if there's no
   music) and its module's file name; music_unlock_player when done. The
   player and its module stay valid until the next music_play, which only
   the main thread calls. */
const xm::XMPlayer *music_lock_player(const char **name);
void music_unlock_player(void);

/* While locked: the output sample (counting as getSamplesRendered does)
   being heard now */
uint64_t music_heard_sample(void);

#endif
