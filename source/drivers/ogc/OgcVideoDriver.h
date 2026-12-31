/****************************************************************************
 * Platform Abstraction Layer (OGC driver)
 * Daryl Borth 2026
 * OgcVideoDriver.h
 ***************************************************************************/
#pragma once

#include <gccore.h>
#include "OgcMediaVideo.h"
#include "../VideoDriver.h"

//!GC/Wii VideoDriver: raw GX, double-buffered XFB.
//!\ingroup grp_ogc
class OgcVideoDriver : public VideoDriver
{
	public:
		OgcVideoDriver();
		~OgcVideoDriver() override;

		void init(int canvasHeight, DisplayAspect aspect) override;
		void shutdown() override;
		void renderMenu() override;
		void startMenuVideo() override;
		void clearScreen(const PixelColor& color) override;

		int getScreenWidth() const override { return screenWidth; }
		int getScreenHeight() const override { return screenHeight; }
		int getRefreshRate() const override { return vmode_60hz ? 60 : 50; }
		float getDeltaTime() const override { return vmode_60hz ? (1.0f / 60.0f) : (1.0f / 50.0f); }
		uint32_t getFrameTimer() override;

		ImageRenderer* getImageRenderer() override { return imageRenderer; }
		GlyphRenderer* getGlyphRenderer() override { return glyphRenderer; }
		OgcMediaVideo* getMediaVideo() override { return mediaVideo; }

		GXRModeObj* getVideoMode() const { return videoMode; };
		//! The console's own preferred mode: the menu's, and the emulator's when no output mode is chosen
		GXRModeObj* findVideoMode();
		//! The mode emulation uses for an output mode setting (an index into
		//! VideoOutputModes.h, or VIDEO_OUTPUT_AUTO). The returned mode is
		//! owned by the driver and stays valid until the next call.
		GXRModeObj* findMediaMode(int requested);
		//! The stock mode findMediaMode() would start from, without changing anything
		const GXRModeObj* mediaModeFor(int requested) const;
		//! False where the output mode cannot be chosen (vWii)
		bool outputModesSupported() const;
		//! False for a mode this console can't show now (a progressive one without a component cable)
		bool isOutputModeAvailable(int index) const;
		//! The VideoOutputModes.h entry that is `mode`, or VIDEO_OUTPUT_AUTO if it is not a stock mode
		int findOutputIndex(const GXRModeObj* mode) const;
		//! The entry emulation will use for `requested`; the preferred mode's entry for auto or one that can't be used (then *fellBack)
		int resolveOutput(int requested, bool* fellBack) const;
		//! The console is set to 16:9, so a 640-wide frame buffer is stretched
		//! sideways on the screen. Known once findVideoMode() has run (init() does).
		bool isWidescreen() const { return widescreen; }
		void setupVideoMode(GXRModeObj* mode);
		//! Waits for the last presented frame to be copied out and displayed, and for
		//! the GPU to finish with it. Leaves the buffer order alone.
		void waitForIdle();
		//! True when waitForIdle() would not have to sleep: the last presented frame
		//! has been copied out and its vertical blank has passed. Never blocks.
		bool isBufferReady() const;
		//! waitForIdle(), then moves on to the other buffer for the next frame.
		void waitForBufferReady();
		void presentBuffer();

		//!For media playback, which draws and shows frames itself.
		//!The buffer that isn't on screen
		u32* getBackBuffer() const;
		//!Shows the back buffer from the next vertical blank. Safe in a retrace callback
		void swapBuffers();
		//!Points the VI back at the buffer last shown, after a mode change
		void showFrontBuffer();
		//!Blackens both buffers
		void clearBuffers();
		//!The caller has configured the VI with `mode` itself: startMenuVideo() keeps it
		void adoptVideoMode(GXRModeObj* mode);

	private:
		void adjustMode(GXRModeObj* mode, bool centreY);

		int screenWidth = 0;
		float tvAspect = 4.0f / 3.0f;    // shape of the TV, fixed at init()
		int screenHeight = 0;
		GXRModeObj *videoMode = nullptr; // Current video mode
		GXRModeObj mediaMode;         // findMediaMode()'s copy of a stock mode
		GXRModeObj *menuMode = nullptr;  // adoptVideoMode()'s, else the preferred mode
		GXRModeObj appliedMode;          // what the VI was last configured with, to tell a changed mode at the same address
		bool appliedValid = false;
		bool vmode_60hz = true;
		bool widescreen = false;

		ImageRenderer* imageRenderer = nullptr;
		GlyphRenderer* glyphRenderer = nullptr;
		OgcMediaVideo* mediaVideo = nullptr;
};

//!GX-backed ImageRenderer for GuiImage/GuiImageData textures.
//!\ingroup grp_ogc
class OgcImageRenderer : public ImageRenderer
{
	public:
		void * createTexture(int width, int height) override;
		void loadTextureData(void * texture, const uint8_t * rgba, int width, int height) override;
		void fillTexture(void * texture, int width, int height, PixelSourceFn source, void * userdata) override;
		void destroyTexture(void * texture) override;
		void drawTexture(void * texture, float xpos, float ypos, uint16_t width, uint16_t height, float degrees, float scaleX, float scaleY, uint8_t alpha) override;
		void drawRectangle(float x, float y, float width, float height, PixelColor color) override;
		void drawMesh(const MeshVertex* vertices, size_t count) override;
		void* createMesh(const MeshVertex* vertices, size_t count) override;
		void destroyMesh(void* mesh) override;
		void drawMeshInstance(void* mesh, float x, float y, float scaleX, float scaleY) override;
};

//!Frees the display lists destroyMesh() set aside. A list can still be waiting in the GX
//!FIFO when its owner lets go of it, so this runs only once the GPU is known to be idle (just
//!after GX_DrawDone()).
void OgcFreeRetiredMeshes();

//!Forgets the retired meshes without freeing them. For when the heap they live in is about to be
//!destroyed wholesale (the menu heap): freeing them afterwards would write into whatever replaced it.
void OgcDiscardRetiredMeshes();

//!GX-backed GlyphRenderer for GuiTextRenderer. Tracks its own GX vertex
//!format index (see setVertexFormat()) so it can be reused across draws.
//!\ingroup grp_ogc
class OgcGlyphRenderer : public GlyphRenderer {
	private:
		uint8_t vertexIndex;
		bool inText;			//!< between beginText() and endText(): the glyph state is already set
		bool textureCacheStale;	//!< glyph texture memory has changed since the texture cache was last invalidated

	public:
		//!\param vtxFmtIndex GX vertex format slot this renderer's draws use
		OgcGlyphRenderer(uint8_t vtxFmtIndex = GX_VTXFMT1);
		~OgcGlyphRenderer() override;

		void* createTexture(uint16_t width, uint16_t height) override;
		void loadTextureData(void* texture, FT_Bitmap* bitmap) override;
		void destroyTexture(void* texture) override;

		void beginText() override;
		void endText() override;
		void drawQuad(void* texture, int16_t screenX, int16_t screenY, uint16_t width, uint16_t height, const PixelColor& color) override;
		void drawQuadF(void* texture, float x, float y, float width, float height, const PixelColor& color) override;
		void drawFeature(int16_t screenX, int16_t screenY, uint16_t width, uint16_t height, const PixelColor& color) override;

		//!Changes which GX vertex format slot subsequent draws use.
		void setVertexFormat(uint8_t vtxFmtIndex);
};
