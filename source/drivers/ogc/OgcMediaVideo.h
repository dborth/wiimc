/****************************************************************************
 * libgui
 *
 * OgcMediaVideo.h
 *
 * GC/Wii media video stub.
 ***************************************************************************/
#pragma once

#include "../MediaVideoDriver.h"

class OgcMediaVideo : public MediaVideoDriver
{
	public:
		void init(VideoDriver* videoDriver) override;
		void resetVideo() override;
		void stopVideo() override;

	private:
		VideoDriver* video = nullptr;
};
