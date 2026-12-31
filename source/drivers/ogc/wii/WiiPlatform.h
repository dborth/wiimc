/****************************************************************************
 * Platform Abstraction Layer (OGC driver)
 * Daryl Borth 2026
 * WiiPlatform.h
 ***************************************************************************/
#pragma once

#include <stdint.h>

#include "../../Platform.h"
#include "../OgcVideoDriver.h"
#include "WiiInputDriver.h"
#include "../OgcThreadDriver.h"
#include "WiiAudioDriver.h"
#include "WiiFileSystemDriver.h"
#include "WiiKeyboardDriver.h"
#include "WiiMouseDriver.h"
#include "../OgcLoggerSysReport.h"
#include "../OgcLoggerUdp.h"
#include "../OgcLoggerUsbGecko.h"
#include "../../LoggerFile.h"

enum {
	EXITACTION_WII_AUTO = 0,
	EXITACTION_WII_RETURN_TO_MENU,
	EXITACTION_WII_POWER_OFF,
	EXITACTION_WII_RETURN_TO_LOADER,
	EXITACTION_WII_LENGTH
};

typedef enum {
	CONSOLE_WII,
	CONSOLE_WIIU_VWII,
	CONSOLE_WIIU_WIIVC,
	CONSOLE_DOLPHIN
} ConsoleType;

bool SupportedIOS(uint32_t ios);
bool SaneIOS(uint32_t ios);

void NotifyWiiShutdownRequested();

//!Wii Platform, built on the shared GC/Wii driver set (OgcVideoDriver,
//!OgcAudioDriver, OgcThreadDriver), WiiInputDriver (the GameCube pads plus the
//!Wiimote and its extensions) and WiiFileSystemDriver
//!for hot-pluggable SD/USB/DVD.
//!\ingroup grp_ogc
class WiiPlatform : public Platform
{
	public:
		WiiPlatform() {}

		void init(const PlatformConfig& config) override;

		SystemEvent getSystemEvent() override;
		Status getStatus() const override { return status; }
		void triggerExit() override;

		//!Called by triggerExit(), possibly from a power button interrupt.
		void setExitHandler(void (*handler)()) { exitHandler = handler; }
		//!IOS to reload to during init(), with cIOS access. 0 keeps the current one.
		void setRequestedIOS(uint32_t ios) { requestedIOS = ios; }
		//!One of EXITACTION_WII_*. A pressed power button overrides it.
		void setExitAction(int action) { exitAction = action; }
		//!Creates the video driver. Not part of init(): its buffers come from
		//!the MEM2 heap, so call it once USB and the network have their memory.
		void initVideo();
		//!Starts the USB keyboard and mouse. Call once the USB stack is up.
		void initUsbInput();
		//!Performs the exit action without tearing down the drivers.
		void exitNow();

		const char* getConsoleDetails() override;
		const char* getMemoryFreeInfo() override;

		void requestExit() override;
		
		bool isWiiU();
		ConsoleType getConsoleType();
		u32 getCPUSpeedMHz();

		AudioDriver* getAudio() override { return audioDriver; }
		VideoDriver* getVideo() override { return videoDriver; }
		InputDriver* getInput() override { return inputDriver; }
		FileSystemDriver* getFileSystem() override { return fileSystemDriver; }
		KeyboardDriver* getKeyboard() override { return keyboardDriver ? keyboardDriver : Platform::getKeyboard(); }
		MouseDriver* getMouse() override { return mouseDriver ? mouseDriver : Platform::getMouse(); }
		ThreadDriver* getThread() override { return threadDriver; }
		Logger* getLogger() override { return logger; }

	protected:
		void shutdown() override;

	private:
		Status status = Status::Running;
		void (*exitHandler)() = nullptr;
		uint32_t requestedIOS = 0;
		int exitAction = EXITACTION_WII_AUTO;
		WiiAudioDriver* audioDriver = nullptr;
		OgcVideoDriver* videoDriver = nullptr;
		WiiInputDriver* inputDriver = nullptr;
		WiiFileSystemDriver* fileSystemDriver = nullptr;
		WiiKeyboardDriver* keyboardDriver = nullptr;
		WiiMouseDriver* mouseDriver = nullptr;
		OgcThreadDriver* threadDriver = nullptr;
		Logger* logger = nullptr;
};
