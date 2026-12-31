/****************************************************************************
 * WiiMC
 *
 * mediaaudio.cpp
 *
 * C interface to the platform's media audio driver, for MPlayer
 ***************************************************************************/
#include "drivers/Platform.h"
#include "drivers/ogc/OgcMediaAudio.h"
#include "mediaaudio.h"

static_assert(MEDIA_AUDIO_BLOCK_SIZE == OgcMediaAudio::BLOCK_SIZE &&
	MEDIA_AUDIO_BLOCK_COUNT == OgcMediaAudio::BLOCK_COUNT, "ring sizes differ");

static MediaAudioDriver *Media()
{
	return platform->getAudio()->getMediaAudio();
}

void MediaAudio_Open(int sampleRate)
{
	Media()->setSampleRate(sampleRate);
	platform->getAudio()->startMediaAudio();
}

void MediaAudio_Close(void)
{
	platform->getAudio()->stopMediaAudio();
}

void MediaAudio_Attach(void)
{
	Media()->attach();
}

void MediaAudio_Reset(void)
{
	Media()->resetAudio();
}

uint8_t *MediaAudio_GetWriteBuffer(void)
{
	return Media()->getWriteBuffer();
}

void MediaAudio_CommitWrite(void)
{
	Media()->commitWrite();
}

void MediaAudio_Play(void)
{
	Media()->play();
}

void MediaAudio_Pause(void)
{
	Media()->pause();
}

void MediaAudio_Resume(void)
{
	Media()->resume();
}

int MediaAudio_GetBufferedBytes(void)
{
	return Media()->getBufferedBytes();
}

int MediaAudio_GetDelayBytes(void)
{
	return Media()->getDelayBytes();
}
