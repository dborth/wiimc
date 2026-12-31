/****************************************************************************
 * libgui
 *
 * MediaAudioDriver.h
 *
 * Audio output for media playback. A stub until the player is moved here.
 ***************************************************************************/
#pragma once

class MediaAudioDriver
{
	public:
		virtual ~MediaAudioDriver() = default;

		virtual void init() = 0;
		//!Clears buffered audio state.
		virtual void resetAudio() = 0;
};
