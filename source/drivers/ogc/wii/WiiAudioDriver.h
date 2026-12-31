/****************************************************************************
 * Platform Abstraction Layer
 * Daryl Borth 2009-2026
 * WiiAudioDriver.h
 ***************************************************************************/
#pragma once

#include <stdint.h>
#include "../../AudioDriver.h"
#include "../OgcMediaAudio.h"

class WiiAudioDriver : public AudioDriver
{
	public:
		~WiiAudioDriver() override;

		void init() override;
		void shutdown() override;
		void startMenuAudio() override;
		void stopMenuAudio() override;
		void startMediaAudio() override;
		void stopMediaAudio() override;

		OgcMediaAudio* getMediaAudio() override { return mediaAudio; }

	private:
		int streamVolume;
		OgcMediaAudio* mediaAudio = nullptr;
};
