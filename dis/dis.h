#include "srapi.h"

/* Demo Int Server (DIS) V1.0 - Header & documentation file */

extern SR_API int dis_version(void);
/* Initialize dis. IMPORTANT. This routine must be called at start of each
** demo part, it will clear the exitkey flag and do other stuff as well...
** returns version number
** 0x100=V1.0
** 0=dis not installed!
*/

extern SR_API int dis_indemo(void);
/* Returns status if the actual demo is running.
** 0=part run from dos
** 1=part run from demo (no mode switches etc)
*/

extern SR_API int dis_waitb(void);
/* waits for border, retuns number of frames since last call.
** (currently returns always 1)
*/

extern SR_API int dis_exit(void);
/* returns 1 if part should exit, 0 if not.
** Currently any key press sets dis_exit return status to 1.
*/

extern SR_API void dis_partstart(void);
/* initializes dis (calls dis_version), if dis is not detected
** exits to dos with an error msg.
*/

extern SR_API void * dis_msgarea(int areanumber);
/* returns a pointer to a 64 byte interpart communications area.
** areanumber is 0..3
*/

extern SR_API int dis_muscode(int);
/* returns a music syncronization code. As a parameter, give the
** code you are waiting, so a skip can be easily done by DIS.
*/

extern SR_API int dis_musplus(void);
/* returns a music syncronization code. As a parameter, give the
** code you are waiting, so a skip can be easily done by DIS.
*/

extern SR_API int dis_musrow(void);
/* returns a music syncronization code. As a parameter, give the
** code you are waiting, so a skip can be easily done by DIS.
*/

extern SR_API void dis_setcopper(int routine_number,void (*routine)(void));
/* routine=1(top of screen)/2(bottom of screen)/3(retrace)
** routine=pointer to routine
*/

extern SR_API void dis_music(int tune, int order, int row);
/* Not in the original DIS: start the music for a part run on its own.
** tune 0=Skaven's (demo_music0.s3m), 1=Purple Motion's (demo_music1.s3m);
** order is an index into the order list (+++ markers counted), row 0..63.
** Without it, the music calls return 0 as when run from DOS.
** Does nothing in the demo (dis_demo), where the demo plays the music.
*/

extern SR_API int dis_muspos(int *order, int *row);
/* The music's order and row (DIS's int 0fch with bx=6, which u2a calls
** inline). Returns 1, or 0 without music.
*/

extern SR_API void dis_demo(void);
extern SR_API int dis_demomusic(int tune, int order, int row);
/* For second (demo.c), which runs the parts in one program as U2.EXE did:
** dis_demo puts DIS in the demo (dis_indemo returns 1, dis_music is ignored);
** dis_demomusic (re)starts the music, like U2.EXE's restartmus,
** and returns 1, or 0 if there is no music.
*/

extern SR_API void dis_alone(int alone);
/* For second: 1 when the part it runs next doesn't follow the part before
** it in the demo (the demo starts there, or an arrow key skipped there), so
** dis_indemo returns 0 and the part sets up its screen as when run from
** DOS, rather than taking over the screen the part before left.
*/

SR_API void dis_setmframe(int frame);
SR_API int dis_getmframe(void);
SR_API int dis_sync(void);
