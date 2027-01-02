/****************************************************************************
 * WiiMC
 * Tantric 2009-2012
 *
 * video.cpp
 * Video routines
 ***************************************************************************/

#include <gccore.h>
#include <ogcsys.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <wiiuse/wpad.h>

#include "input.h"
#include "gui.h"
#include "menu.h"
#include "wiimc.h"
#include "mplayersupport.h"
#include "utils/mem2_manager.h"
#include "settings.h"

#include "drivers/ogc/OgcVideoDriver.h"

extern "C" {

bool drawGui = false;

// set by the player to ask for one clean frame and then the menus
int copyScreen = 0;
extern int pause_gui;

}

/****************************************************************************
 * PlayerVideoClient
 *
 * The player's controls, and the app's other business, while video plays
 ***************************************************************************/
extern bool point_on;

class PlayerVideoClient : public MediaVideoClient
{
    public:
        bool drawOverlay(bool tiled) override
        {
            ReadInput();

            // a tiled frame's halves read it only while the pointer shows: a
            // GameCube controller would register each press twice
            if(!tiled || point_on)
                MPlayerInput();

            if(!drawGui)
                return wiiIsPaused();

            platform->getVideo()->resetUIState(); // reconfigure GX for GUI
            DoMPlayerGuiDraw(); // draw GUI
            return true;
        }

        void beginTiledFrame() override
        {
            if(point_on)
                return;

            ReadInput();
            MPlayerInput();
        }

        bool menuRequested() override { return copyScreen == 1; }
        bool stopRequested() override { return controlledbygui == 2; }

        void handOver(bool redraw) override
        {
            copyScreen = 0;
            if(redraw)
            {
                wiiPause();
                wiiPause();
            }
            pause_gui = 1;
        }

    private:
        static void ReadInput()
        {
            UpdatePads(true);
            PausedVideoDim();
        }
};

static PlayerVideoClient playerVideoClient;
MediaVideoClient *const playerVideo = &playerVideoClient;
