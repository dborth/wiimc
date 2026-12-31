/****************************************************************************
 * libgui
 *
 * MediaVideoDriver.h
 *
 * Video output for media playback. A stub until the player is moved here.
 ***************************************************************************/
#pragma once

class VideoDriver;

class MediaVideoDriver
{
	public:
		virtual ~MediaVideoDriver() = default;

		virtual void init(VideoDriver* videoDriver) = 0;
		//!Takes the display for playback. Also used to take it back from the menu.
		virtual void resetVideo() = 0;
		//!Gives up the display, eg. for the menu.
		virtual void stopVideo() = 0;
};
