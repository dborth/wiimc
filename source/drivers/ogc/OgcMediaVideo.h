/****************************************************************************
 * libgui
 *
 * OgcMediaVideo.h
 *
 * GC/Wii video output for media playback. MPlayer drives it through the C
 * functions in osdep/gx_supp.h.
 ***************************************************************************/
#pragma once

#include "../MediaVideoDriver.h"

class OgcMediaVideo : public MediaVideoDriver
{
	public:
		void init(VideoDriver* videoDriver) override;
		void resetVideo() override;
		void stopVideo() override;
		void setSettings(const MediaVideoSettings& settings) override;
		void setClient(MediaVideoClient* client) override;

	private:
		VideoDriver* video = nullptr;
};
