/****************************************************************************
 * libgui
 *
 * MediaAudioDriver.h
 *
 * Audio output for media playback: a ring of fixed size PCM blocks, filled
 * by the player and drained by the hardware. Samples are signed 16-bit
 * stereo, in the order the hardware takes them.
 ***************************************************************************/
#pragma once

#include <stdint.h>

class MediaAudioDriver
{
	public:
		virtual ~MediaAudioDriver() = default;

		virtual void init() = 0;
		//!Output rate for the next startMediaAudio()
		virtual void setSampleRate(int rate) = 0;
		//!Takes the audio interface again after something else has used it
		virtual void attach() = 0;
		//!Clears buffered audio state.
		virtual void resetAudio() = 0;

		//!The block to fill next
		virtual uint8_t* getWriteBuffer() = 0;
		//!Queues the block returned by getWriteBuffer()
		virtual void commitWrite() = 0;

		//!Starts output of the queued blocks, unless already playing
		virtual void play() = 0;
		//!Plays silence, keeping the queued blocks
		virtual void pause() = 0;
		virtual void resume() = 0;

		//!Bytes queued and not yet handed to the hardware
		virtual int getBufferedBytes() = 0;
		//!Bytes not yet heard, including the block being played
		virtual int getDelayBytes() = 0;
};
