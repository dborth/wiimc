/****************************************************************************
 * libgui
 *
 * MediaVideoDriver.h
 *
 * Video output for media playback. A stub until the player is moved here.
 ***************************************************************************/
#pragma once

class VideoDriver;

//!The app's preferences that playback video depends on
struct MediaVideoSettings
{
	//!What to do with interlaced video: 0 nothing, 1 switch a progressive
	//!screen to an interlaced mode, 2 deflicker
	int interlaceHandle = 0;
	bool doubleStrike = false; //!< 240p
	bool force576p = false;
	bool tiledRender = false;  //!< 720 pixels wide video may be drawn in two halves
	bool wideViWidth = false;  //!< the picture spans the whole line, overscan too
};

//!What the app does while video plays. Called on the thread that draws it.
class MediaVideoClient
{
	public:
		virtual ~MediaVideoClient() = default;

		//!Reads input and draws over the frame as it needs to.
		//!\param tiled the frame is drawn in two halves, and this is one of them
		//!\return true if it may have drawn, so the picture's graphics state
		//!must be set up again
		virtual bool drawOverlay(bool tiled) = 0;
		//!A tiled frame is about to be drawn: input that can't wait for its halves
		virtual void beginTiledFrame() = 0;

		//!True if the app wants the display. The driver then draws a frame
		//!without the overlay, and calls handOver().
		virtual bool menuRequested() = 0;
		//!True if playback is ending, not just giving up the display
		virtual bool stopRequested() = 0;
		//!\param redraw the frame was only just drawn without tiles, and a
		//!paused player has to show it again
		virtual void handOver(bool redraw) = 0;

		//!Sets the copy to the TV picture: with the flicker filter, or without
		virtual void setDeflicker(bool on) = 0;
		//!Sets the copy filter the app's settings call for
		virtual void restoreCopyFilter() = 0;
		//!Keep the screen blank for this many menu frames, to hide a mode change
		virtual void blankMenuFrames(unsigned frames) = 0;
};

class MediaVideoDriver
{
	public:
		virtual ~MediaVideoDriver() = default;

		virtual void init(VideoDriver* videoDriver) = 0;
		//!Call before playback, and whenever the preferences change
		virtual void setSettings(const MediaVideoSettings& settings) { (void)settings; }
		//!Required before playback on a driver that draws video
		virtual void setClient(MediaVideoClient* client) { (void)client; }
		//!Takes the display for playback. Also used to take it back from the menu.
		virtual void resetVideo() = 0;
		//!Gives up the display, eg. for the menu.
		virtual void stopVideo() = 0;
};
