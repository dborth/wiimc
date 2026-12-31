/****************************************************************************
 * Platform Abstraction Layer (OGC driver)
 * Daryl Borth 2009-2026
 * WiiPlatform.cpp
 ***************************************************************************/
#include <gccore.h>
#include <ogc/machine/processor.h>
#include <malloc.h>
#include <stdio.h>
#include <string.h>

#include "WiiPlatform.h"

extern "C" {
extern void __exception_setreload(int t);
s32 __STM_Close();
s32 __STM_Init();
}

// Drivers are switched on as the WiiMC code they replace is removed
static constexpr bool kUseInput = false;      // input, keyboard and mouse
static constexpr bool kUseAudio = false;
static constexpr bool kUseVideo = false;
static constexpr bool kUseFileSystem = false;

/****************************************************************************
 * Shutdown/reset
 ***************************************************************************/

// Status::Exiting alone doesn't tell requestExit() what to do below
static bool hardwarePowerOffRequested = false;

void NotifyWiiShutdownRequested() { hardwarePowerOffRequested = true; platform->triggerExit(); }

void WiiPlatform::triggerExit()
{
	status = Status::Exiting;

	if(exitHandler)
		exitHandler();
}

SystemEvent WiiPlatform::getSystemEvent()
{
	if(platform->getStatus() == Status::Exiting)
		return SystemEvent::ShutdownRequested;

	static bool wasResetDown = false;
	bool isResetDown = SYS_ResetButtonDown();
	bool justPressed = isResetDown && !wasResetDown;
	wasResetDown = isResetDown;

	if(justPressed)
		return SystemEvent::ResetRequested;

	return SystemEvent::None;
}

/****************************************************************************
 * IOS Check
 ***************************************************************************/
static bool IsDolphinEmulator() {
	static int isDolphin = -1;

	if(isDolphin >= 0)
		return (bool)isDolphin;

	s32 fd = IOS_Open("/dev/dolphin", 0);

	if (fd >= 0) {
		IOS_Close(fd);
		isDolphin = 1;
		return true;
	}
	isDolphin = 0;
	return false;
}

bool SupportedIOS(uint32_t ios)
{
	if(IsDolphinEmulator()) {
		return true;
	}

	if(ios == 58 || ios == 61 || ios == 202 || ios == 249)
		return true;

	return false;
}

bool SaneIOS(uint32_t ios)
{
	if(IsDolphinEmulator()) {
		return true;
	}

	bool res = false;
	u32 num_titles=0;
	u32 tmd_size;

	if(ios > 200)
		return false;

	if (ES_GetNumTitles(&num_titles) < 0)
		return false;

	if(num_titles < 1)
		return false;

	u64 *titles = (u64 *)memalign(32, num_titles * sizeof(u64) + 32);

	if(!titles)
		return false;

	if (ES_GetTitles(titles, num_titles) < 0)
	{
		free(titles);
		return false;
	}

	u32 *tmdbuffer = (u32 *)memalign(32, MAX_SIGNED_TMD_SIZE);

	if(!tmdbuffer)
	{
		free(titles);
		return false;
	}

	for(u32 n=0; n < num_titles; n++)
	{
		if((titles[n] & 0xFFFFFFFF) != ios)
			continue;

		if (ES_GetStoredTMDSize(titles[n], &tmd_size) < 0)
			break;

		if (tmd_size > 4096)
			break;

		if (ES_GetStoredTMD(titles[n], (signed_blob *)tmdbuffer, tmd_size) < 0)
			break;

		if (tmdbuffer[1] || tmdbuffer[2])
		{
			res = true;
			break;
		}
	}
	free(tmdbuffer);
	free(titles);
	return res;
}

/****************************************************************************
 * cIOS access
 ***************************************************************************/
// Gives the IOS loaded next full access rights, which the screen dimmer needs
static void CiosAccess()
{
	if(read32(0x0D800064) != 0xFFFFFFFF) // AHBPROT
		return;

	static const u16 ticket_check[] = {
		0x685B,         // ldr  r3, [r3, #4] ; Get TMD pointer
		0x22EC, 0x0052, // movs r2, 0x1D8    ; Set offset of access rights field in TMD
		0x189B,         // adds r3, r3, r2   ; Add offset to TMD pointer
		0x681B,         // ldr  r3, [r3]     ; Load access rights
		0x4698,         // mov  r8, r3       ; Store it for the DVD video bitcheck later
		0x07DB          // lsls r3, r3, 0x1F ; check AHBPROT bit
	};

	u16 * const start = (u16 *)0x939F0000; // ES module
	u16 * const end = start + 0x4000;

	write16(0x0D8B420A, 2); // disable MEM2 protection

	for(u16 *patchme = start; patchme < end; patchme++)
	{
		if(!memcmp(patchme, ticket_check, sizeof(ticket_check)))
		{
			patchme[4] = 0x23FF; // li r3, 0xFF ; full access rights
			DCFlushRange(patchme + 4, 2);
			break;
		}
	}
}

/****************************************************************************
 * init/shutdown
 ***************************************************************************/
void WiiPlatform::init(const PlatformConfig& config)
{
	L2Enhance();

	u32 ios = IOS_GetVersion();

	if(requestedIOS)
	{
		CiosAccess();
		IOS_ReloadIOS(requestedIOS);
	}
	else if(!SupportedIOS(ios))
	{
		s32 preferred = IOS_GetPreferredVersion();

		if(SupportedIOS(preferred))
			IOS_ReloadIOS(preferred);
	}

	this->config = config;

	__exception_setreload(8);

	this->threadDriver = new OgcThreadDriver();
	this->threadDriver->init();

	// Power button. After any IOS reload, which drops the STM connection
	__STM_Close();
	__STM_Init();
	SYS_SetPowerCallback(NotifyWiiShutdownRequested);

	if(kUseVideo)
	{
		this->videoDriver = new OgcVideoDriver();
		this->videoDriver->init(config.canvasHeight, config.displayAspect);
	}

	if(kUseAudio)
	{
		this->audioDriver = new WiiAudioDriver();
		this->audioDriver->init();
	}

	if(kUseInput)
	{
		this->inputDriver = new WiiInputDriver();
		this->inputDriver->init();
	}

	if(kUseFileSystem)
	{
		this->fileSystemDriver = new WiiFileSystemDriver();
		this->fileSystemDriver->init();
	}

	if(kUseInput)
	{
		// After the filesystem driver, which brings up the USB stack
		this->keyboardDriver = new WiiKeyboardDriver();
		this->keyboardDriver->init();

		this->mouseDriver = new WiiMouseDriver();
		this->mouseDriver->init();
	}

#if LOGGING_ENABLED
	this->logger = new Logger();
	this->logger->registerBackend(LOGGER_OSREPORT,	new OgcLoggerSysReport());
	this->logger->registerBackend(LOGGER_UDP,		new OgcLoggerUdp());
	this->logger->registerBackend(LOGGER_SERIAL,	new OgcLoggerUsbGecko());
	this->logger->registerBackend(LOGGER_FILE,		new LoggerFile());

	LogConfig logConfig;
	static const int deviceCandidates[] = { DEVICE_SD, DEVICE_USB };

	const char * mountPath = this->fileSystemDriver ? FindFirstMountedPath(this->fileSystemDriver, deviceCandidates, 2) : "";

	if(mountPath[0] != '\0') {
		// mountPath already ends in "/" (eg. "sd:/") - no separator needed.
		snprintf(logConfig.filePath, sizeof(logConfig.filePath), "%sdebug.log", mountPath);
	}

	this->logger->init(logConfig);
#endif
}

void WiiPlatform::shutdown()
{
	if (logger) {
		logger->shutdown();
		delete logger;
		logger = nullptr;
	}

	if (mouseDriver) {
		mouseDriver->shutdown();
		delete mouseDriver;
		mouseDriver = nullptr;
	}

	if (keyboardDriver) {
		keyboardDriver->shutdown();
		delete keyboardDriver;
		keyboardDriver = nullptr;
	}

	if (fileSystemDriver) {
		fileSystemDriver->shutdown();
		delete fileSystemDriver;
		fileSystemDriver = nullptr;
	}

	if (inputDriver) {
		inputDriver->shutdown();
		delete inputDriver;
		inputDriver = nullptr;
	}

	if (audioDriver) {
		audioDriver->shutdown();
		delete audioDriver;
		audioDriver = nullptr;
	}

	if (videoDriver) {
		videoDriver->shutdown();
		delete videoDriver;
		videoDriver = nullptr;
	}

	if (threadDriver) {
		threadDriver->shutdown();
		delete threadDriver;
		threadDriver = nullptr;
	}
}

/****************************************************************************
 * Console/memory info
 ***************************************************************************/

bool WiiPlatform::isWiiU() {
	return (*(vu16*)0xCD8005A0 == 0xCAFE) || (*(vu32*)0xCD8000A0 & 0x00080000);
}

ConsoleType WiiPlatform::getConsoleType() {
	if (IsDolphinEmulator()) {
		return CONSOLE_DOLPHIN;
	}

	if (isWiiU()) {
		if (inputDriver && inputDriver->isWiiVC()) {
			return CONSOLE_WIIU_WIIVC;
		}
		return CONSOLE_WIIU_VWII;
	}

	return CONSOLE_WII;
}

u32 WiiPlatform::getCPUSpeedMHz() {
	u32 busClock = SYS_GetBusFrequency(); // ~243 MHz on Wii/vWii
	f32 multiplier = SYS_GetCoreMultiplier(); // 3x standard, 5x+ under unlocked vWii/VC

	if (multiplier > 0.0f) {
		f32 coreClockHz = (f32)busClock * multiplier;
		return (u32)(coreClockHz / 1000000.0f);
	}
	return SYS_GetCoreFrequency() / 1000000; // Fallback
}

const char* WiiPlatform::getConsoleDetails() {
	static char description[64];
	ConsoleType type = getConsoleType();
	u32 mhz = getCPUSpeedMHz();

	char speedStr[16];
	if (mhz >= 1000) {
		snprintf(speedStr, sizeof(speedStr), "%.2f GHz", mhz / 1000.0f);
	} else {
		snprintf(speedStr, sizeof(speedStr), "%u MHz", mhz);
	}

	switch(type) {
		case CONSOLE_WII:
			snprintf(description, sizeof(description), "Wii (%s), IOS: %d", speedStr, IOS_GetVersion());
			break;

		case CONSOLE_WIIU_VWII:
			snprintf(description, sizeof(description), "vWii (%s), IOS: %d", speedStr, IOS_GetVersion());
			break;

		case CONSOLE_WIIU_WIIVC:
			snprintf(description, sizeof(description), "Wii U VC (%s), IOS: %d", speedStr, IOS_GetVersion());
			break;

		case CONSOLE_DOLPHIN:
			snprintf(description, sizeof(description), "Dolphin Emulator");
			break;
	}

	return description;
}

const char* WiiPlatform::getMemoryFreeInfo() {
	static char memoryFreeInfo[50];

	// Wii uses libogc2's malloc_wii split-heap mspace wrapper.
	// fordblks tracks the actual free memory inside the MEM1 pool.
	struct mallinfo mi = mem1_mallinfo();
	float mem1_mb = (float)mi.fordblks / (1024.0f * 1024.0f);

	uint32_t mem2_bytes = SYS_GetArena2Size();
	float mem2_mb = (float)mem2_bytes / (1024.0f * 1024.0f);

	snprintf(memoryFreeInfo, sizeof(memoryFreeInfo), "MEM1 free: %.2fMB, MEM2 free: %.2fMB", mem1_mb, mem2_mb);

	return memoryFreeInfo;
}

/****************************************************************************
 * Exit
 ***************************************************************************/
void WiiPlatform::requestExit()
{
	this->shutdown();
	this->exitNow();
}

void WiiPlatform::exitNow()
{
	if(hardwarePowerOffRequested || exitAction == EXITACTION_WII_POWER_OFF)
		SYS_ResetSystem(SYS_POWEROFF, 0, FALSE);
	else if(exitAction == EXITACTION_WII_RETURN_TO_MENU)
		SYS_ResetSystem(SYS_RETURNTOMENU, 0, FALSE);

	exit(0);
}
