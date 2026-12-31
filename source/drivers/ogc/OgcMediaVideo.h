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

		//!Shows each finished frame from the retrace callback.
		static void installCallbacks();

	private:
		VideoDriver* video = nullptr;
};
