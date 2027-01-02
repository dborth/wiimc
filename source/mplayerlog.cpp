/****************************************************************************
 * WiiMC
 *
 * mplayerlog.cpp
 *
 * Sends MPlayer's messages (and FFmpeg's and libass's, which it passes on)
 * to the log
 ***************************************************************************/

#include "drivers/Logger.h"

#if LOGGING_ENABLED
#include "drivers/Mutex.h"
#include "mplayer/mp_msg.h"

static void LogMplayerLine(int lev, const char *line)
{
    if(lev <= MSGL_ERR)
        LOG_ERROR("[mplayer] %s", line);
    else if(lev == MSGL_WARN)
        LOG_WARN("[mplayer] %s", line);
    else if(lev <= MSGL_INFO)
        LOG_INFO("[mplayer] %s", line);
    else
        LOG_DEBUG("[mplayer] %s", line);
}
#endif

// MPlayer builds some lines from several messages, and the logger writes each
// call as a line of its own, so hold the text until its line ends
extern "C" void wiiLogMplayerMessage(int lev, const char *msg)
{
#if LOGGING_ENABLED
    if(lev == MSGL_STATUS) // the status line, repeated for every frame
        return;

    static Mutex lock; // the player and cache threads both log
    static char line[448];
    static unsigned int length = 0;
    static int severity = MSGL_DBG5; // the most severe part of the line

    MutexLock guard(lock);

    for(; *msg; msg++)
    {
        bool end = (*msg == '\n' || *msg == '\r');

        if(!end)
        {
            line[length++] = *msg;
            if(lev < severity)
                severity = lev;
        }

        if((end && length > 0) || length == sizeof(line) - 1)
        {
            line[length] = 0;
            LogMplayerLine(severity, line);
            length = 0;
            severity = MSGL_DBG5;
        }
    }
#else
    (void)lev;
    (void)msg;
#endif
}
