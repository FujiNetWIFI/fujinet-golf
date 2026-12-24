/* sound.h -- what the game asks for; each platform makes its own sound of
 * it (the server's OP_SOUND ids, proto.h SND_*, plus a few of the client's
 * own). On the Atari: two voices, the link has the other two. */
#ifndef SOUND_H
#define SOUND_H

#include <stdint.h>

enum { UI_TICK = 0x40, UI_SELECT, UI_GO, UI_ERROR, UI_TURN };

void snd_init(void);
void snd_cue(uint8_t id, uint8_t size);   /* SND_* or UI_* */
void snd_stop(void);

#endif
