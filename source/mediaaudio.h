/****************************************************************************
 * WiiMC
 *
 * mediaaudio.h
 *
 * C interface to the platform's media audio driver, for MPlayer
 ***************************************************************************/
#ifndef MEDIAAUDIO_H
#define MEDIAAUDIO_H

#include <stdint.h>

#define MEDIA_AUDIO_BLOCK_SIZE  4096
#define MEDIA_AUDIO_BLOCK_COUNT 32

#ifdef __cplusplus
extern "C" {
#endif

void MediaAudio_Open(int sampleRate);
void MediaAudio_Close(void);
void MediaAudio_Attach(void);
void MediaAudio_Reset(void);
uint8_t *MediaAudio_GetWriteBuffer(void);
void MediaAudio_CommitWrite(void);
void MediaAudio_Play(void);
void MediaAudio_Pause(void);
void MediaAudio_Resume(void);
int MediaAudio_GetBufferedBytes(void);
int MediaAudio_GetDelayBytes(void);

#ifdef __cplusplus
}
#endif

#endif
