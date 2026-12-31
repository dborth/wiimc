/****************************************************************************
 * libgui
 *
 * OgcMediaAudio.h
 *
 * GC/Wii media audio stub.
 ***************************************************************************/
#pragma once

#include "../MediaAudioDriver.h"

class OgcMediaAudio : public MediaAudioDriver
{
	public:
		void init() override;
		void resetAudio() override;
		void startAudio();
		void stopAudio();
};
