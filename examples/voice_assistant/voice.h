#ifndef VOICE_ASSISTANT_VOICE_H
#define VOICE_ASSISTANT_VOICE_H
#include <stdbool.h>
#include <stdint.h>

bool voice_listen(void);
bool voice_release(void);
/* 1: released and fully sent, 0: continue, -1: failed. */
int voice_upload(int32_t socket, uint32_t now);
bool voice_speak(void);
bool voice_has_room(void);
bool voice_enqueue(const void *packet, uint32_t size);
void voice_finish_speech(void);
/* 1: all queued audio finished, 0: continue, -1: failed. */
int voice_play(uint32_t now);
void voice_close(void);
#endif
