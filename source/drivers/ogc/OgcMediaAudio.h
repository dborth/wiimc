/****************************************************************************
 * libgui
 *
 * OgcMediaAudio.h
 *
 * GC/Wii media audio: a ring of DMA blocks on the AI.
 ***************************************************************************/
#pragma once

#include <gctypes.h>
#include "../MediaAudioDriver.h"

class OgcMediaAudio : public MediaAudioDriver
{
	public:
		static constexpr int BLOCK_SIZE = 4096;
		static constexpr int BLOCK_COUNT = 32;

		void init() override;
		void setSampleRate(int rate) override { sampleRate = rate; }
		void attach() override;
		void resetAudio() override;

		//!Takes over the AI with an empty queue. DMA starts from play().
		void startAudio();
		//!Lets the current block finish, then stops DMA
		void stopAudio();

		uint8_t* getWriteBuffer() override;
		void commitWrite() override;

		void play() override;
		void pause() override;
		void resume() override;

		int getBufferedBytes() override { return buffered; }
		int getDelayBytes() override;

	private:
		static void dmaCallback();
		void switchBuffers();
		void clearBuffers();

		int sampleRate = 48000;
		volatile bool playing = false;
		u8 bufferFill = 0;
		u8 bufferPlay = 0;
		volatile int buffered = 0; // also lowered by the DMA interrupt
};
