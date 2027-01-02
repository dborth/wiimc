/****************************************************************************
 * Platform Abstraction Layer (OGC driver)
 * Daryl Borth 2009-2026
 * OgcVideoDriver.cpp
 ***************************************************************************/
#include <gccore.h>
#include <ogcsys.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <malloc.h>
#include <unistd.h>
#include <wiiuse/wpad.h>
#include <ogc/machine/processor.h>
#include <ogc/irq.h>

#include "OgcVideoDriver.h"
#include "../VideoOutputModes.h"

#ifdef HW_RVL
#include "wii/WiiPlatform.h"
#include "utils/vi_encoder.h"
#endif


/*** 2D Video ***/
static u32 *xfb[2] = { nullptr, nullptr }; // Double buffered
static volatile int whichfb = 0; // the buffer last shown

#define MAX_FB_WIDTH 720
#define MAX_FB_HEIGHT 576
#define DEFAULT_FIFO_SIZE (384 * 1024)

static volatile unsigned int copynow = GX_FALSE;
static unsigned char gp_fifo[DEFAULT_FIFO_SIZE] ATTRIBUTE_ALIGN (32);
Mtx GXmodelView2D;

static volatile uint32_t systemFrameTimer = 0; // incremented from the retrace callback
bool progressive = false;

/****************************************************************************
 * VideoThreading
 ***************************************************************************/
static lwp_t vbthread = LWP_THREAD_NULL;
static lwpq_t render_queue;          // Queue for the main thread to sleep on
static lwpq_t vb_queue;              // Queue for the VSync thread to sleep on
static volatile bool vb_done = true; // Tracks if the VSync thread has completed its wait
static volatile bool vb_wait = false; // Tracks if the VSync thread should begin waiting

/****************************************************************************
 * vbgetback
 *
 * This callback enables the emulator to keep running while waiting for a
 * vertical blank.
 ***************************************************************************/
static void * vbgetback (void *arg)
{
	while (1)
	{
		u32 level;
		level = IRQ_Disable();
		while (!vb_wait)
		{
			LWP_ThreadSleep(vb_queue);     // Sleep safely until waitForBufferReady kicks us off
		}
		vb_wait = false;
		IRQ_Restore(level);

		VIDEO_WaitVSync();                 // Wait for video vertical blank

		level = IRQ_Disable();
		vb_done = true;
		LWP_ThreadSignal(render_queue);    // Instantly alert the main thread
		IRQ_Restore(level);
	}
	return nullptr;
}

/****************************************************************************
 * copy_to_xfb
 *
 * Stock code to copy the GX buffer to the current display mode.
 * Also increments the frameticker, as it's called for each vb.
 ***************************************************************************/
static inline void
copy_to_xfb (u32 arg)
{
	if (copynow == GX_TRUE)
	{
		GX_CopyDisp (xfb[whichfb], GX_TRUE);
		GX_Flush ();
		copynow = GX_FALSE;
		LWP_ThreadSignal(render_queue); // Wake up the main thread if it is waiting for the copy
	}
	++systemFrameTimer;
}

uint32_t OgcVideoDriver::getFrameTimer()
{
    return systemFrameTimer;
}

/****************************************************************************
 * Stock modes
 *
 * The modes VideoOutputModes.h lists, in the same order, taken from the
 * libogc2 globals (ogc/video_types.h). Nothing here is ever edited: a mode
 * that is used is copied first (findMediaMode).
 ***************************************************************************/
static GXRModeObj * const stockModes[] = {
#define X(name, label) &TV##name,
	VIDEO_OUTPUT_MODES(X)
#undef X
};

static bool IsProgressiveMode(const GXRModeObj * mode)
{
	return (mode->viTVMode & 3) == VI_PROGRESSIVE;
}

//! Field by field: the struct has padding, which memcmp() would compare too
static bool SameMode(const GXRModeObj * a, const GXRModeObj * b)
{
	return a->viTVMode == b->viTVMode && a->fbWidth == b->fbWidth && a->efbHeight == b->efbHeight
		&& a->xfbHeight == b->xfbHeight && a->viXOrigin == b->viXOrigin && a->viYOrigin == b->viYOrigin
		&& a->viWidth == b->viWidth && a->viHeight == b->viHeight && a->xfbMode == b->xfbMode
		&& a->field_rendering == b->field_rendering && a->aa == b->aa
		&& memcmp(a->sample_pattern, b->sample_pattern, sizeof(a->sample_pattern)) == 0
		&& memcmp(a->vfilter, b->vfilter, sizeof(a->vfilter)) == 0
		&& a->copy_interlaced == b->copy_interlaced;
}

//! True if the mode drives the screen without interlacing (single field or progressive)
static bool IsNonInterlaced(const GXRModeObj * mode)
{
	return (mode->viTVMode & 3) == VI_NON_INTERLACE || (mode->viTVMode & 3) == VI_PROGRESSIVE;
}

/****************************************************************************
 * setupVideoMode
 *
 * Applies the given video mode to the VI. The driver keeps its own copy, so
 * the caller's can be a temporary, and modes are compared by what is in them:
 * the preferred mode is a shared global that findVideoMode() rewrites.
 ***************************************************************************/
void OgcVideoDriver::setupVideoMode(const GXRModeObj * mode, bool showPicture)
{
	if(videoMode && SameMode(videoMode, mode))
		return;

	// Detect if we are transitioning between Progressive and Interlaced, or
	// between TV standards (the signal changes, so the TV needs a moment too)
	bool mode_switch = false;
	if (videoMode) {
		if (IsNonInterlaced(videoMode) != IsNonInterlaced(mode)
			|| (videoMode->viTVMode >> 2) != (mode->viTVMode >> 2)) {
			mode_switch = true;
		}
	}

	currentMode = *mode;
	videoMode = &currentMode;

	VIDEO_SetPostRetraceCallback (NULL);
	copynow = GX_FALSE;
	VIDEO_Configure (videoMode);
	VIDEO_Flush();

	// Clear framebuffers
	// Force clear the maximum allocated size (640*576*2 bytes) to YUYV Black
	// Prevents out-of-phase pink flashes when shrinking to 240p
	u32 max_xfb_words = (MAX_FB_WIDTH * MAX_FB_HEIGHT * 2) / 4;
	for(u32 i = 0; i < max_xfb_words; i++) {
		xfb[0][i] = COLOR_BLACK;
		xfb[1][i] = COLOR_BLACK;
	}

	// Flush the CPU data cache so the VI immediately sees the cleared memory
	DCFlushRange(xfb[0], MAX_FB_WIDTH * MAX_FB_HEIGHT * 2);
	DCFlushRange(xfb[1], MAX_FB_WIDTH * MAX_FB_HEIGHT * 2);

	VIDEO_SetNextFramebuffer (xfb[whichfb]);

	// If the hardware sync is changing, hold the black screen for one extra frame
	// to allow the TV DAC to lock before un-blanking.
	if (showPicture && mode_switch) {
		VIDEO_SetBlack(true);
		VIDEO_Flush();
		VIDEO_WaitForFlush();
	}

	if (showPicture)
		VIDEO_SetBlack (false);
	VIDEO_Flush ();
	VIDEO_WaitForFlush ();

	VIDEO_SetPostRetraceCallback ((VIRetraceCallback)copy_to_xfb);
}

/****************************************************************************
 * adjustMode
 *
 * What every mode we use gets: the horizontal size the TV overscan needs, the
 * origin that centres it, and the refresh rate the emulator paces itself to.
 * The origin the mode itself gives is kept for a vertical position that is
 * not ours to guess: single-field modes state it in field lines (VIDEO_Configure
 * doubles it), so recentring them like an interlaced mode would put them low.
 ***************************************************************************/
void OgcVideoDriver::adjustMode(GXRModeObj * mode, bool centreY)
{
	// check for progressive scan
	progressive = IsProgressiveMode(mode);

	#ifdef HW_RVL
	widescreen = (CONF_GetAspectRatio() == CONF_ASPECT_16_9);
	mode->viWidth = widescreen ? 711 : 704;

	if ((mode->viTVMode >> 2) == VI_PAL)
	{
		vmode_60hz = false;
		mode->viXOrigin = (VI_MAX_WIDTH_PAL - mode->viWidth) / 2;
		if (centreY)
			mode->viYOrigin = (VI_MAX_HEIGHT_PAL - mode->viHeight) / 2;
	}
	else
	{
		vmode_60hz = true;
		mode->viXOrigin = (VI_MAX_WIDTH_NTSC - mode->viWidth) / 2;
		if (centreY)
			mode->viYOrigin = (VI_MAX_HEIGHT_NTSC - mode->viHeight) / 2;
	}

	// the console's screen position setting
	s8 hoffset = 0;
	if (CONF_GetDisplayOffsetH(&hoffset) == 0)
		mode->viXOrigin += hoffset;
	#endif
}

/****************************************************************************
 * findVideoMode
 *
 * The console's own preferred mode (its video, aspect and progressive
 * settings), also configures original video modes. This is the menu's mode
 * and the emulator's when no output mode is chosen.
 ***************************************************************************/
GXRModeObj* OgcVideoDriver::findVideoMode()
{
	GXRModeObj * mode = VIDEO_GetPreferredMode(NULL);

	mode->fbWidth = 640;
	mode->xfbHeight = (mode == &TVPal576IntDfScale) ? 576 : 480;
	adjustMode(mode, true);
	return mode;
}

/****************************************************************************
 * Output modes (Wii)
 *
 * Vi and the EFB are set up from a GXRModeObj, so a chosen mode is only
 * ever a different one of those. The mode changes only when setupVideoMode()
 * is given another: the menus are drawn in whichever is in use.
 ***************************************************************************/
bool OgcVideoDriver::outputModesSupported() const
{
	#ifdef HW_RVL
	// vWii (a Wii U running Wii software) is not offered it: the Wii U's own
	// output stage converts what the Wii mode produces, and what a 240 line or
	// PAL mode does through it has not been checked
	return !static_cast<WiiPlatform*>(platform)->isWiiU();
	#else
	return false;
	#endif
}

bool OgcVideoDriver::isOutputModeAvailable(int index) const
{
	if(index < 0 || index >= VideoOutput_Count())
		return false;

	// progressive modes need a cable that carries them
	if(IsProgressiveMode(stockModes[index]))
		return VIDEO_HaveComponentCable() != 0;

	return true;
}

int OgcVideoDriver::findOutputIndex(const GXRModeObj * mode) const
{
	for(int i = 0; i < VideoOutput_Count(); i++)
	{
		if(stockModes[i] == mode)
			return i;
	}
	return VIDEO_OUTPUT_AUTO;
}

int OgcVideoDriver::resolveOutput(int requested, bool * fellBack) const
{
	const int preferred = findOutputIndex(VIDEO_GetPreferredMode(NULL));

	if(fellBack)
		*fellBack = false;

	if(requested == VIDEO_OUTPUT_AUTO || !outputModesSupported())
		return preferred;

	if(!isOutputModeAvailable(requested))
	{
		if(fellBack)
			*fellBack = true;
		return preferred;
	}
	return requested;
}

const GXRModeObj * OgcVideoDriver::mediaModeFor(int requested) const
{
	const int index = resolveOutput(requested, NULL);

	return (index == VIDEO_OUTPUT_AUTO) ? VIDEO_GetPreferredMode(NULL) : stockModes[index];
}

/****************************************************************************
 * findMediaMode
 *
 * The mode emulation uses. The preferred mode itself when nothing is chosen
 * (or what is chosen is the preferred mode, or cannot be used); otherwise a
 * copy of the stock mode, since adjustMode() edits what it is given and the
 * stock modes are shared with libogc.
 ***************************************************************************/
GXRModeObj* OgcVideoDriver::findMediaMode(int requested)
{
	const GXRModeObj * stock = mediaModeFor(requested);

	if(stock == VIDEO_GetPreferredMode(NULL))
		return findVideoMode();

	mediaMode = *stock;
	adjustMode(&mediaMode, false);
	return &mediaMode;
}

/****************************************************************************
 * startMenuVideo
 *
 * Takes the display for the menu, in the video mode in use
****************************************************************************/
void OgcVideoDriver::startMenuVideo()
{
	f32 yscale;
	u32 xfbHeight;

	GX_SetCurrentGXThread(); // back from the player's thread
	mediaVideo->stopVideo();

	// clears the bg to color and clears the z buffer
	GXColor background = {0, 0, 0, 255};
	GX_SetCopyClear (background, GX_MAX_Z24);

	GX_SetScissor(0,0,videoMode->fbWidth,videoMode->efbHeight);
	GX_SetDispCopyFrame2Field(videoMode->copy_interlaced);
	GX_SetDispCopySrc(0,0,videoMode->fbWidth,videoMode->efbHeight);
	yscale = GX_GetYScaleFactor(videoMode->efbHeight,videoMode->xfbHeight);
	xfbHeight = GX_SetDispCopyYScale(yscale);
	GX_SetDispCopyDst(videoMode->fbWidth,xfbHeight);
	static u8 lightFilter[7] = { 0, 8, 11, 26, 11, 8, 0 };
	GX_SetCopyFilter(videoMode->aa, videoMode->sample_pattern, GX_TRUE, videoMode->xfbMode == VI_XFBMODE_DF ? lightFilter : videoMode->vfilter);
	GX_SetFieldMode(videoMode->field_rendering,((videoMode->viHeight/videoMode->efbHeight==2)?GX_ENABLE:GX_DISABLE));

	if (videoMode->aa)
		GX_SetPixelFmt(GX_PF_RGB565_Z16, GX_ZC_LINEAR);
	else
		GX_SetPixelFmt(GX_PF_RGB8_Z24, GX_ZC_LINEAR);

	// Refitted each time, as the video mode can be changed in the settings. The canvas may
	// overhang the frame buffer by a pixel at the sides
	setView(ViewTransform::Fit(screenWidth, screenHeight, videoMode->fbWidth, videoMode->efbHeight, tvAspect));

	resetUIState();
	GX_SetAlphaUpdate(GX_TRUE);
}

/****************************************************************************
 * resetUIState
 *
 * The state the UI draws with. Also used over video, which leaves its own
 ****************************************************************************/
void OgcVideoDriver::resetUIState()
{
	Mtx44 p;

	setShowingMenu(true);

	// setup the vertex descriptor
	// tells the flipper to expect direct data
	GX_ClearVtxDesc();
	GX_InvVtxCache ();
	GX_InvalidateTexAll();

	GX_SetVtxDesc(GX_VA_TEX0, GX_NONE);
	GX_SetVtxDesc(GX_VA_POS, GX_DIRECT);
	GX_SetVtxDesc (GX_VA_CLR0, GX_DIRECT);

	GX_SetVtxAttrFmt (GX_VTXFMT0, GX_VA_POS, GX_POS_XYZ, GX_F32, 0);
	GX_SetVtxAttrFmt (GX_VTXFMT0, GX_VA_CLR0, GX_CLR_RGBA, GX_RGBA8, 0);
	GX_SetVtxAttrFmt(GX_VTXFMT0, GX_VA_TEX0, GX_TEX_ST, GX_F32, 0);
	GX_SetZMode (GX_FALSE, GX_LEQUAL, GX_TRUE);

	GX_SetNumChans(1);
	GX_SetNumTexGens(1);
	GX_SetNumTevStages(1);

	GX_SetTevOp (GX_TEVSTAGE0, GX_PASSCLR);
	GX_SetTevOrder(GX_TEVSTAGE0, GX_TEXCOORD0, GX_TEXMAP0, GX_COLOR0A0);
	GX_SetTexCoordGen(GX_TEXCOORD0, GX_TG_MTX2x4, GX_TG_TEX0, GX_IDENTITY);

	guMtxIdentity(GXmodelView2D);
	guMtxTransApply (GXmodelView2D, GXmodelView2D, 0.0F, 0.0F, -50.0F);
	GX_LoadPosMtxImm(GXmodelView2D,GX_PNMTX0);

	guOrtho(p,0,screenHeight,0,screenWidth,0,300);
	GX_LoadProjectionMtx(p, GX_ORTHOGRAPHIC);
	GX_SetViewport(1.0f/24.0f,1.0f/24.0f,videoMode->fbWidth,videoMode->efbHeight,0,1);
	GX_SetBlendMode(GX_BM_BLEND, GX_BL_SRCALPHA, GX_BL_INVSRCALPHA, GX_LO_CLEAR);

	// the player may have used the text's vertex format
	static_cast<OgcGlyphRenderer *>(glyphRenderer)->setVertexFormat(GX_VTXFMT1);
}

/****************************************************************************
 * Copy filter
 *
 * The flicker filter blends each line with the two around it. An interlaced
 * TV shows every other line in turn, so a detail one line high, such as a
 * button's edge, flickers or cannot be seen without it. The menus get it on
 * such a TV. Video gets it when the Deflicker setting asks for it. The Night
 * Filter dims the picture with the filter that doesn't blend.
 ***************************************************************************/
bool OgcVideoDriver::hasFlickerFilter() const
{
	const bool interlaced = (videoMode->viTVMode & 3) == VI_INTERLACE;
	return settings.deflicker || (interlaced && !settings.nightFilter);
}

int OgcVideoDriver::getCopyLight() const
{
	return (!settings.nightFilter || hasFlickerFilter()) ? 64 : 64 - NIGHT_OFF;
}

void OgcVideoDriver::setSettings(const VideoSettings& newSettings)
{
	const bool deflickerChanged = newSettings.deflicker != settings.deflicker;
	settings = newSettings;

	// the Night Filter is faded to by renderMenu()
	if(deflickerChanged)
		restoreCopyFilter();
}

void OgcVideoDriver::setDeflicker(bool on)
{
	if(!on)
	{
		setSharpFilter();
		return;
	}

	if((videoMode->viTVMode & 3) == VI_NON_INTERLACE) // 240p
		return;

	u8 filter[7] = {8, 8, 10, 12, 10, 8, 8};
	GX_SetCopyFilter(videoMode->aa, videoMode->sample_pattern, GX_TRUE, filter);
	GX_Flush();
}

void OgcVideoDriver::setSharpFilter()
{
	u8 filter[7] = {0, 0, 21, nightLevel, 21, 0, 0};
	GX_SetCopyFilter(videoMode->aa, videoMode->sample_pattern, GX_TRUE, filter);
	GX_Flush();
}

void OgcVideoDriver::restoreCopyFilter()
{
	setDeflicker(settings.deflicker || (showingMenu && hasFlickerFilter()));
}

void OgcVideoDriver::setShowingMenu(bool menu)
{
	showingMenu = menu;
	restoreCopyFilter();
}

void OgcVideoDriver::stepNightFade()
{
	const u8 target = settings.nightFilter ? 0 : NIGHT_OFF;
	if(nightLevel == target)
		return;

	nightLevel += target > nightLevel ? 1 : -1;
	setSharpFilter();

	if(nightLevel == NIGHT_OFF)
		restoreCopyFilter(); // the fade is over

	VIDEO_Flush();
}

u32 * OgcVideoDriver::getBackBuffer() const
{
	return xfb[whichfb ^ 1];
}

void OgcVideoDriver::swapBuffers()
{
	whichfb ^= 1;
	VIDEO_SetNextFramebuffer(xfb[whichfb]);
	VIDEO_Flush();
}

void OgcVideoDriver::clearBuffers()
{
	const u32 words = (MAX_FB_WIDTH * MAX_FB_HEIGHT * 2) / 4;
	for(u32 i = 0; i < words; i++) {
		xfb[0][i] = COLOR_BLACK;
		xfb[1][i] = COLOR_BLACK;
	}
}

void OgcVideoDriver::waitForIdle()
{
	u32 level;

	// Ensure previous frame copy and background VSync block have finished cleanly
	level = IRQ_Disable();
	while (!vb_done || (copynow == GX_TRUE))
	{
		LWP_ThreadSleep(render_queue); // Halts main thread with 0 CPU load until signals occur
	}
	IRQ_Restore(level);

	// Guarantee the GPU has fully finished rendering the PREVIOUS frame
	// before we begin swizzling new data into texture memory.
	GX_DrawDone();
	OgcFreeRetiredMeshes();
}

bool OgcVideoDriver::isBufferReady() const
{
	// The same condition waitForIdle() sleeps on. Both are volatile and each
	// is only ever written from one side, so a plain read is enough
	return vb_done && copynow != GX_TRUE;
}

void OgcVideoDriver::waitForBufferReady()
{
	waitForIdle();
	whichfb ^= 1;
}

void OgcVideoDriver::presentBuffer()
{
	// EFB is ready to be copied into XFB
	VIDEO_SetNextFramebuffer(xfb[whichfb]);
	VIDEO_Flush();
	copynow = GX_TRUE;

	// Reset state and signal background VSync thread to begin waiting for next blanking interval
	u32 level;
	level = IRQ_Disable();
	vb_done = false;
	vb_wait = true;
	LWP_ThreadSignal(vb_queue);
	IRQ_Restore(level);
}

OgcVideoDriver::OgcVideoDriver()
{

}

OgcVideoDriver::~OgcVideoDriver()
{
	delete mediaVideo;
	delete imageRenderer;
	delete glyphRenderer;
}

/****************************************************************************
 * init
 *
 * This function MUST be called at startup.
 ***************************************************************************/
void OgcVideoDriver::init(int canvasHeight, DisplayAspect aspect)
{
	screenHeight = canvasHeight;

	VIDEO_Init();

	// Allocate the video buffers. Sized for the largest supported mode
	// (640x576, 2 bytes per pixel) so the same buffers serve every mode.
	const u32 xfbSize = MAX_FB_WIDTH * MAX_FB_HEIGHT * 2;
	xfb[0] = (u32 *) mem2_malloc(xfbSize);
	xfb[1] = (u32 *) mem2_malloc(xfbSize);
	DCInvalidateRange(xfb[0], xfbSize);
	DCInvalidateRange(xfb[1], xfbSize);
	xfb[0] = (u32 *) MEM_K0_TO_K1 (xfb[0]);
	xfb[1] = (u32 *) MEM_K0_TO_K1 (xfb[1]);

	GXRModeObj *rmode = findVideoMode();

#ifdef HW_RVL
	// vWii widescreen patch by tueidj: on a Wii U set to 16:9, the picture
	// fills the screen's width
	if (widescreen && (*(u32*)(0xCD8005A0) >> 16) == 0xCAFE) // Wii U
	{
		write32(0xd8006a0, 0x30000004), mask32(0xd8006a8, 0, 2);
	}
#endif

	// stays black until the first few menu frames are drawn, which keeps
	// garbage off the screen when a channel loads the app
	blankFrames(4);
	setupVideoMode(rmode, false);

	// The shape of the TV. The Wii has a setting for it; a GameCube has to be told
	float detected = 4.0f / 3.0f;
	#ifdef HW_RVL
	if (CONF_GetAspectRatio() == CONF_ASPECT_16_9)
		detected = 16.0f / 9.0f;
	#endif
	tvAspect = ViewTransform::AspectOf(aspect, detected);
	screenWidth = ViewTransform::CanvasWidth(canvasHeight, tvAspect);
	if(screenWidth > canvasHeight * 16 / 9)
		screenWidth = canvasHeight * 16 / 9 + 1; // 854 at 480, not 856
	setView(ViewTransform::Fit(screenWidth, screenHeight, rmode->fbWidth, rmode->efbHeight, tvAspect));

	// Setup synchronization queues
	LWP_InitQueue(&render_queue);
	LWP_InitQueue(&vb_queue);
	vb_done = true;
	LWP_CreateThread (&vbthread, vbgetback, NULL, NULL, 0, 68);

	// Initialise GX
	GXColor background = { 0, 0, 0, 0xff };
	memset (gp_fifo, 0, DEFAULT_FIFO_SIZE);
	GX_Init (&gp_fifo, DEFAULT_FIFO_SIZE);
	GX_SetCopyClear (background, GX_MAX_Z24);
	GX_SetDispCopyGamma (GX_GM_1_0);
	GX_SetCullMode (GX_CULL_NONE);

	mediaVideo = new OgcMediaVideo();
	mediaVideo->init(this);

	imageRenderer = new OgcImageRenderer();
	glyphRenderer = new OgcGlyphRenderer();

	#ifdef HW_RVL
	// TODO: Should this be a setting?
	VIDEO_SetTrapFilter(1);
	#endif
}

void OgcVideoDriver::shutdown()
{
	mediaVideo->stopVideo();
	GX_AbortFrame();
	GX_Flush();
	OgcFreeRetiredMeshes(); // the abort left the GPU idle

	VIDEO_SetBlack(TRUE);
	VIDEO_Flush();
	// let the black picture reach the screen before the app goes
	VIDEO_WaitVSync();
	VIDEO_WaitVSync();
}

/****************************************************************************
 * renderMenu
 *
 * Renders everything current sent to GX, and flushes video
 ***************************************************************************/
void OgcVideoDriver::renderMenu()
{
	whichfb ^= 1; // flip framebuffer
	GX_SetZMode(GX_TRUE, GX_LEQUAL, GX_TRUE);
	GX_SetColorUpdate(GX_TRUE);
	GX_CopyDisp(xfb[whichfb],GX_TRUE);
	GX_DrawDone();
	OgcFreeRetiredMeshes();
	VIDEO_SetNextFramebuffer(xfb[whichfb]);
	VIDEO_Flush();
	VIDEO_WaitForFlush();

	stepNightFade();

	if(framesToBlank > 0 && --framesToBlank == 0)
		VIDEO_SetBlack(FALSE);
}

void OgcVideoDriver::blankFrames(int frames)
{
	if(frames != 0)
		VIDEO_SetBlack(TRUE);
	if(framesToBlank != BLANK_UNTIL_SHOWN)
		framesToBlank = frames;
}

void OgcVideoDriver::clearScreen(const PixelColor& color)
{
    GXColor background = { color.r, color.g, color.b, color.a };
    GX_SetCopyClear(background, GX_MAX_Z24);
}

void* OgcImageRenderer::createTexture(int width, int height)
{
	int padWidth = width + (4 - width % 4) % 4;
	int padHeight = height + (4 - height % 4) % 4;
	int len = (padWidth * padHeight) * 4;
	if (len % 32) len += (32 - len % 32);
	return memalign(32, len);
}

// GX RGBA8 textures are stored as 4x4 tiles, each tile split into a 32-byte
// AR plane followed by a 32-byte GB plane. Both loadTextureData() and
// fillTexture() write into that same layout; this just computes the byte
// offset of tile-relative pixel (x,y)'s AR pair within the buffer (the GB
// pair for the same pixel sits at offset+32).
static inline uint32_t OgcTiledPixelOffset(int x, int y, int padWidth)
{
	return ((((y >> 2) * (padWidth >> 2) + (x >> 2)) << 5) + ((y & 3) << 2) + (x & 3)) << 1;
}

void OgcImageRenderer::loadTextureData(void* texture, const uint8_t* rgba, int width, int height)
{
	if(!texture || !rgba) return;
	uint8_t* dst = (uint8_t*)texture;
	int padWidth = width + (4 - width % 4) % 4;
	int padHeight = height + (4 - height % 4) % 4;

	for (int y = 0; y < padHeight; y++) {
		for (int x = 0; x < padWidth; x++) {
			uint32_t offset = OgcTiledPixelOffset(x, y, padWidth);
			if (y >= height || x >= width) {
				dst[offset] = 0; dst[offset+1] = 255; dst[offset+32] = 255; dst[offset+33] = 255;
			} else {
				const uint8_t* src = rgba + (y * width + x) * 4;
				dst[offset]   = src[3]; // A
				dst[offset+1] = src[0]; // R
				dst[offset+32] = src[1]; // G
				dst[offset+33] = src[2]; // B
			}
		}
	}

	int len = (padWidth * padHeight) * 4;
	if (len % 32) len += (32 - len % 32);
	DCFlushRange(dst, len);
}

void OgcImageRenderer::fillTexture(void* texture, int width, int height, ImageRenderer::PixelSourceFn source, void* userdata)
{
	if(!texture || !source) return;
	uint8_t* dst = (uint8_t*)texture;
	int padWidth = width + (4 - width % 4) % 4;
	int padHeight = height + (4 - height % 4) % 4;

	PixelColor c;
	for (int y = 0; y < padHeight; y++) {
		for (int x = 0; x < padWidth; x++) {
			uint32_t offset = OgcTiledPixelOffset(x, y, padWidth);
			if (y >= height || x >= width) {
				dst[offset] = 0; dst[offset+1] = 255; dst[offset+32] = 255; dst[offset+33] = 255;
				continue;
			}

			source(x, y, &c, userdata);
			dst[offset]    = c.a;
			dst[offset+1]  = c.r;
			dst[offset+32] = c.g;
			dst[offset+33] = c.b;
		}
	}

	int len = (padWidth * padHeight) * 4;
	if (len % 32) len += (32 - len % 32);
	DCFlushRange(dst, len);
}

void OgcImageRenderer::destroyTexture(void * texture)
{
	if(texture)
		free(texture);
}

void OgcImageRenderer::drawTexture(void * texture, float xpos, float ypos, uint16_t width, uint16_t height, float degrees, float scaleX, float scaleY, uint8_t alpha)
{
	if(!texture)
		return;

	GXTexObj texObj;

	GX_InitTexObj(&texObj, texture, width, height, GX_TF_RGBA8, GX_CLAMP, GX_CLAMP, GX_FALSE);
	GX_LoadTexObj(&texObj, GX_TEXMAP0);
	GX_InvalidateTexAll();

	GX_SetTevOp (GX_TEVSTAGE0, GX_MODULATE);
	GX_SetVtxDesc (GX_VA_TEX0, GX_DIRECT);

	Mtx m,m1,m2, mv;
	width  >>= 1;
	height >>= 1;

	guMtxScale(m1, scaleX, scaleY, 1.0);
	guVector axis = (guVector) {0 , 0, 1 };
	guMtxRotAxisDeg (m2, &axis, degrees);
	guMtxConcat(m2,m1,m);

	guMtxTransApply(m,m, xpos+width,ypos+height,0);
	guMtxConcat (GXmodelView2D, m, mv);
	GX_LoadPosMtxImm (mv, GX_PNMTX0);

	GX_Begin(GX_QUADS, GX_VTXFMT0,4);
	GX_Position3f32(-width, -height,  0);
	GX_Color4u8(0xFF,0xFF,0xFF,alpha);
	GX_TexCoord2f32(0, 0);

	GX_Position3f32(width, -height,  0);
	GX_Color4u8(0xFF,0xFF,0xFF,alpha);
	GX_TexCoord2f32(1, 0);

	GX_Position3f32(width, height,  0);
	GX_Color4u8(0xFF,0xFF,0xFF,alpha);
	GX_TexCoord2f32(1, 1);

	GX_Position3f32(-width, height,  0);
	GX_Color4u8(0xFF,0xFF,0xFF,alpha);
	GX_TexCoord2f32(0, 1);
	GX_End();
	GX_LoadPosMtxImm (GXmodelView2D, GX_PNMTX0);

	GX_SetTevOp (GX_TEVSTAGE0, GX_PASSCLR);
	GX_SetVtxDesc (GX_VA_TEX0, GX_NONE);
}

// The layers' colour is already multiplied by builtAlpha, as the menu's other images are, so at
// that alpha the graphics chip only puts them together and rounds nothing
void OgcImageRenderer::drawLayers(float xpos, float ypos, uint16_t width, uint16_t height,
	const uint8_t * red, const uint8_t * green, const uint8_t * blue,
	float scaleX, float scaleY, uint8_t alpha, uint8_t builtAlpha)
{
	if(!red || !green || !blue || builtAlpha == 0)
		return;

	const uint8_t * layers[3] = { red, green, blue };
	static const GXColor masks[3] = { {255, 0, 0, 0}, {0, 255, 0, 0}, {0, 0, 255, 0} };
	for(int i = 0; i < 3; i++)
	{
		GXTexObj texObj;
		GX_InitTexObj(&texObj, const_cast<uint8_t *>(layers[i]), width, height, GX_TF_I8, GX_CLAMP, GX_CLAMP, GX_FALSE);
		// Each pixel takes one texel whole, as the menu's images do at an
		// image's own size. The image is made to be drawn pixel for pixel.
		GX_InitTexObjFilterMode(&texObj, GX_NEAR, GX_NEAR);
		GX_LoadTexObj(&texObj, GX_TEXMAP0 + i);

		// colour = previous + layer x its colour's mask
		const u8 stage = GX_TEVSTAGE0 + i;
		GX_SetTevOrder(stage, GX_TEXCOORD0, GX_TEXMAP0 + i, GX_COLOR0A0);
		GX_SetTevKColor(GX_KCOLOR0 + i, masks[i]);
		GX_SetTevKColorSel(stage, GX_TEV_KCSEL_K0 + i);
		GX_SetTevColorIn(stage, GX_CC_ZERO, GX_CC_TEXC, GX_CC_KONST, i == 0 ? GX_CC_ZERO : GX_CC_CPREV);
		GX_SetTevColorOp(stage, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_TRUE, GX_TEVPREV);
		GX_SetTevAlphaIn(stage, GX_CA_ZERO, GX_CA_ZERO, GX_CA_ZERO, GX_CA_ZERO);
		GX_SetTevAlphaOp(stage, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_TRUE, GX_TEVPREV);
	}
	GX_InvalidateTexAll();

	// colour = the layers x the vertex colour (255 at builtAlpha), alpha = the vertex's
	GX_SetTevOrder(GX_TEVSTAGE3, GX_TEXCOORDNULL, GX_TEXMAP_NULL, GX_COLOR0A0);
	GX_SetTevColorIn(GX_TEVSTAGE3, GX_CC_ZERO, GX_CC_CPREV, GX_CC_RASC, GX_CC_ZERO);
	GX_SetTevColorOp(GX_TEVSTAGE3, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_TRUE, GX_TEVPREV);
	GX_SetTevAlphaIn(GX_TEVSTAGE3, GX_CA_ZERO, GX_CA_ZERO, GX_CA_ZERO, GX_CA_RASA);
	GX_SetTevAlphaOp(GX_TEVSTAGE3, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_TRUE, GX_TEVPREV);
	GX_SetNumTevStages(4);

	GX_SetVtxDesc (GX_VA_TEX0, GX_DIRECT);
	// the layers are premultiplied; every other draw is not
	GX_SetBlendMode(GX_BM_BLEND, GX_BL_ONE, GX_BL_INVSRCALPHA, GX_LO_CLEAR);

	int light = (255 * alpha + builtAlpha / 2) / builtAlpha;
	if(light > 255)
		light = 255;

	Mtx m, mv;
	const f32 halfW = width * 0.5f, halfH = height * 0.5f;
	guMtxIdentity(m);
	guMtxScaleApply(m, m, scaleX, scaleY, 1.0);
	guMtxTransApply(m, m, xpos + halfW, ypos + halfH, 0);
	guMtxConcat(GXmodelView2D, m, mv);
	GX_LoadPosMtxImm(mv, GX_PNMTX0);

	GX_Begin(GX_QUADS, GX_VTXFMT0, 4);
	GX_Position3f32(-halfW, -halfH, 0);
	GX_Color4u8(light, light, light, alpha);
	GX_TexCoord2f32(0, 0);
	GX_Position3f32(halfW, -halfH, 0);
	GX_Color4u8(light, light, light, alpha);
	GX_TexCoord2f32(1, 0);
	GX_Position3f32(halfW, halfH, 0);
	GX_Color4u8(light, light, light, alpha);
	GX_TexCoord2f32(1, 1);
	GX_Position3f32(-halfW, halfH, 0);
	GX_Color4u8(light, light, light, alpha);
	GX_TexCoord2f32(0, 1);
	GX_End();

	GX_LoadPosMtxImm(GXmodelView2D, GX_PNMTX0);
	GX_SetNumTevStages(1);
	GX_SetTevOrder(GX_TEVSTAGE0, GX_TEXCOORD0, GX_TEXMAP0, GX_COLOR0A0);
	GX_SetTevKColorSel(GX_TEVSTAGE0, GX_TEV_KCSEL_1);
	GX_SetTevOp(GX_TEVSTAGE0, GX_PASSCLR);
	GX_SetVtxDesc (GX_VA_TEX0, GX_NONE);
	GX_SetBlendMode(GX_BM_BLEND, GX_BL_SRCALPHA, GX_BL_INVSRCALPHA, GX_LO_CLEAR);
}

void OgcImageRenderer::drawRectangle(float x, float y, float width, float height, PixelColor color)
{
	long n = 4;
	float x2 = x+width;
	float y2 = y+height;
	guVector v[] = {{x,y,0.0f}, {x2,y,0.0f}, {x2,y2,0.0f}, {x,y2,0.0f}, {x,y,0.0f}};

	GX_Begin(GX_TRIANGLEFAN, GX_VTXFMT0, n);
	for(long i=0; i<n; ++i)
	{
		GX_Position3f32(v[i].x, v[i].y,  v[i].z);
		GX_Color4u8(color.r, color.g, color.b, color.a);
	}
	GX_End();
}

void OgcImageRenderer::drawMesh(const MeshVertex* vertices, size_t count)
{
	// Same GX state as drawRectangle(): TEV pass-through of the per-vertex color,
	// no texture coordinates, culling off. A GX_Begin() takes at most 65535
	// vertices, which is also a multiple of 3, so a long list splits cleanly.
	if(!vertices)
		return;
	count -= count % 3;

	while(count > 0)
	{
		const uint16_t n = (uint16_t)(count > 65535 ? 65535 : count);

		GX_Begin(GX_TRIANGLES, GX_VTXFMT0, n);
		for(uint16_t i = 0; i < n; ++i)
		{
			const MeshVertex& v = vertices[i];
			GX_Position3f32(v.x, v.y, 0.0f);
			GX_Color4u8(v.c.r, v.c.g, v.c.b, v.c.a);
		}
		GX_End();

		vertices += n;
		count -= n;
	}
}

// A mesh kept as a GX display list: the GX_Begin()/vertex/GX_End() commands recorded once, then
// replayed by the GPU reading them straight from memory, so drawing one costs the CPU a matrix
// load and a call command instead of 16 bytes through the FIFO for every vertex.
struct OgcMesh
{
	void * list;
	u32 size;
	OgcMesh * next; //!< Link in the retired list
};

static OgcMesh * retiredMeshes = nullptr;

void * OgcImageRenderer::createMesh(const MeshVertex* vertices, size_t count)
{
	if(!vertices)
		return nullptr;
	count -= count % 3;
	if(count == 0)
		return nullptr;

	// Each GX_Begin() is a 3-byte command followed by 16 bytes per vertex (3 floats and RGBA8).
	// A display list must start on a 32-byte boundary and be a multiple of 32 bytes long; the
	// extra 32 is room for the padding GX_EndDispList() adds.
	const size_t begins = (count + 65534) / 65535;
	const size_t bytes = (begins * 3 + count * 16 + 63) & ~(size_t)31;

	void * list = malloc(bytes);
	if(!list)
		return nullptr;

	// Recorded from the current GX state, which is the menu's: the same vertex description and
	// format drawMesh() relies on. Not tied to the matrix; that is loaded per draw.
	DCInvalidateRange(list, bytes);
	GX_BeginDispList(list, bytes);
	const MeshVertex * v = vertices;
	size_t left = count;
	while(left > 0)
	{
		const uint16_t n = (uint16_t)(left > 65535 ? 65535 : left);

		GX_Begin(GX_TRIANGLES, GX_VTXFMT0, n);
		for(uint16_t i = 0; i < n; ++i)
		{
			GX_Position3f32(v[i].x, v[i].y, 0.0f);
			GX_Color4u8(v[i].c.r, v[i].c.g, v[i].c.b, v[i].c.a);
		}
		GX_End();

		v += n;
		left -= n;
	}
	const u32 used = GX_EndDispList();
	if(used == 0) // didn't fit
	{
		free(list);
		return nullptr;
	}
	DCFlushRange(list, used);

	OgcMesh * m = (OgcMesh *)malloc(sizeof(OgcMesh));
	if(!m)
	{
		free(list);
		return nullptr;
	}
	m->list = list;
	m->size = used;
	m->next = nullptr;
	return m;
}

void OgcImageRenderer::destroyMesh(void * mesh)
{
	OgcMesh * m = (OgcMesh *)mesh;
	if(!m)
		return;

	// The GPU may not have read the list yet; OgcFreeRetiredMeshes() frees it once it has
	u32 level;
	level = IRQ_Disable();
	m->next = retiredMeshes;
	retiredMeshes = m;
	IRQ_Restore(level);
}

void OgcFreeRetiredMeshes()
{
	u32 level;
	level = IRQ_Disable();
	OgcMesh * m = retiredMeshes;
	retiredMeshes = nullptr;
	IRQ_Restore(level);

	while(m)
	{
		OgcMesh * next = m->next;
		free(m->list);
		free(m);
		m = next;
	}
}

void OgcDiscardRetiredMeshes()
{
	u32 level;
	level = IRQ_Disable();
	retiredMeshes = nullptr;
	IRQ_Restore(level);
}

void OgcImageRenderer::drawMeshInstance(void * mesh, float x, float y, float scaleX, float scaleY)
{
	const OgcMesh * m = (const OgcMesh *)mesh;
	if(!m)
		return;

	// Place the mesh with the position matrix, the way drawTexture() places a quad, instead of
	// transforming every vertex on the CPU
	Mtx t, mv;
	guMtxScale(t, scaleX, scaleY, 1.0f);
	guMtxTransApply(t, t, x, y, 0.0f);
	guMtxConcat(GXmodelView2D, t, mv);
	GX_LoadPosMtxImm(mv, GX_PNMTX0);
	GX_CallDispList(m->list, m->size);
	GX_LoadPosMtxImm(GXmodelView2D, GX_PNMTX0);
}
