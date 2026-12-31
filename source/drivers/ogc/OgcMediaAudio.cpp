/****************************************************************************
 * libgui
 *
 * OgcMediaAudio.cpp
 *
 * GC/Wii media audio. The DMA handling comes from MPlayer's ao_gekko.c
 * (dhewg, Tantric, rodries and Extrems).
 ***************************************************************************/
#include <string.h>
#include <unistd.h>
#include <ogcsys.h>
#include <ogc/machine/processor.h>
#include <ogc/lwp_watchdog.h>

#include "OgcMediaAudio.h"

static u8 buffers[OgcMediaAudio::BLOCK_COUNT][OgcMediaAudio::BLOCK_SIZE] ATTRIBUTE_ALIGN(32);
static u8 silence[OgcMediaAudio::BLOCK_SIZE] ATTRIBUTE_ALIGN(32);

// the instance the DMA interrupt feeds
static OgcMediaAudio* instance = nullptr;

void OgcMediaAudio::dmaCallback()
{
	if (instance)
		instance->switchBuffers();
}

void OgcMediaAudio::switchBuffers()
{
	if (playing && buffered > 0)
	{
		AUDIO_InitDMA((u32)buffers[bufferPlay], BLOCK_SIZE);
		bufferPlay = (bufferPlay + 1) % BLOCK_COUNT;
		buffered -= BLOCK_SIZE;
	}
	else
	{
		AUDIO_InitDMA((u32)silence, BLOCK_SIZE);
	}
}

// Lets the block the DMA is playing finish. A stopped DMA keeps the count
// of what it had left, which then never reaches zero: closing the output
// stops it anywhere in a block, and a seek straight after a track switch
// resets the new output before anything plays. So wait only while it runs,
// and for no more than a few blocks.
static void finishDmaBlock()
{
	u64 start = gettime();

	while(AUDIO_GetDMAEnableFlag() && AUDIO_GetDMABytesLeft() > 0 &&
		ticks_to_millisecs(diff_ticks(start, gettime())) < 100)
		usleep(100);
}

void OgcMediaAudio::clearBuffers()
{
	bufferFill = 0;
	bufferPlay = 0;
	buffered = 0;

	memset(buffers, 0, sizeof(buffers));
	DCFlushRange(buffers, sizeof(buffers));
}

void OgcMediaAudio::init()
{
	instance = this;
	memset(silence, 0, sizeof(silence));
	DCFlushRange(silence, sizeof(silence));
	clearBuffers();
}

void OgcMediaAudio::attach()
{
	AUDIO_RegisterDMACallback(dmaCallback);
}

void OgcMediaAudio::startAudio()
{
	AUDIO_StopDMA();

	playing = false;
	clearBuffers();

	AUDIO_SetDSPSampleRate(sampleRate == 32000 ? AI_SAMPLERATE_32KHZ : AI_SAMPLERATE_48KHZ);
	attach();
}

void OgcMediaAudio::resetAudio()
{
	AUDIO_RegisterDMACallback(NULL);
	finishDmaBlock();

	playing = false;
	clearBuffers();
	attach();
}

void OgcMediaAudio::stopAudio()
{
	resetAudio();
	AUDIO_RegisterDMACallback(NULL);
	finishDmaBlock();
	AUDIO_StopDMA();
}

uint8_t* OgcMediaAudio::getWriteBuffer()
{
	return buffers[bufferFill];
}

void OgcMediaAudio::commitWrite()
{
	DCStoreRangeNoSync(buffers[bufferFill], BLOCK_SIZE);
	bufferFill = (bufferFill + 1) % BLOCK_COUNT;

	// a plain += here could lose a decrement made by switchBuffers() meanwhile
	u32 level;
	_CPU_ISR_Disable(level);
	buffered += BLOCK_SIZE;
	_CPU_ISR_Restore(level);
}

void OgcMediaAudio::play()
{
	if (playing)
		return;

	playing = true;
	switchBuffers();
	AUDIO_StartDMA();
}

void OgcMediaAudio::pause()
{
	playing = false;
}

void OgcMediaAudio::resume()
{
	playing = true;

	if (AUDIO_GetDMAEnableFlag() == 0)
	{
		switchBuffers();
		AUDIO_StartDMA();
	}
}

int OgcMediaAudio::getDelayBytes()
{
	return playing ? buffered + AUDIO_GetDMABytesLeft() : buffered;
}
