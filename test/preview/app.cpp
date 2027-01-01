// What the menus call that is not the menus: the player, the network, YouTube and the hardware.
// A "video" or "song" is only a position that counts up, so the playback controls can be seen.
#include <pthread.h>
#include <sys/time.h>
#include <string>
#include <ogc/conf.h>
#include <di/di.h>

#include "HostPlatform.h"
#include "drivers/MediaVideoDriver.h"
#include "drivers/TouchGesture.h"
#include "gui.h"
#include "menu.h"
#include "wiimc.h"
#include "settings.h"
#include "input.h"
#include "filelist.h"
#include "fileop.h"
#include "filebrowser.h"
#include "worker.h"
#include "networkop.h"
#include "youtube.h"
#include "theme.h"
#include "utils/http.h"
#include "utils/playlog.h"
#include "utils/jmemsrc.h"

Platform *platform = NULL;

// ---------------------------------------------------------------- video
int screenwidth = 640, screenheight = 480;
bool drawGui = false;
u8 night = 0;

void UpdateCopyFilter() {}
void UpdateMenuVideo() {}
bool MenuFlickerFilter() { return false; }
int MenuCopyLight() { return 64; }

// three grey I8 layers (tiles of 8 x 4), one each for red, green and blue
void Menu_DrawLayers(f32 xpos, f32 ypos, u16 width, u16 height, u8 red[], u8 green[], u8 blue[],
    f32 scaleX, f32 scaleY, u8 alpha, u8)
{
    static ImageRenderer *images = platform->getVideo()->getImageRenderer();
    static void *texture = images->createTexture(width, height);
    static std::string rgba;
    rgba.resize((size_t)width * height * 4);
    for (int y = 0; y < height; y++)
        for (int x = 0; x < width; x++) {
            const int o = (((y >> 2) * (width >> 3) + (x >> 3)) << 5) + ((y & 3) << 3) + (x & 7);
            u8 *p = (u8 *)&rgba[((size_t)y * width + x) * 4];
            p[0] = red[o];
            p[1] = green[o];
            p[2] = blue[o];
            p[3] = 255;
        }
    images->loadTextureData(texture, (const u8 *)rgba.data(), width, height);
    images->drawTexture(texture, xpos, ypos, width, height, 0, scaleX, scaleY, alpha);
}

class HostMedia : public MediaVideoDriver
{
    public:
        void init(VideoDriver *) override {}
        void resetVideo() override {}
        void stopVideo() override {}
};
MediaVideoDriver *HostMediaVideo() { static HostMedia media; return &media; }

// ---------------------------------------------------------------- libogc
static u64 usecs()
{
    timeval t;
    gettimeofday(&t, NULL);
    return (u64)t.tv_sec * 1000000 + t.tv_usec;
}

extern "C" {
u64 gettime(void) { return usecs(); }
u64 SYS_GetSystemTime(void) { return usecs(); }
u64 ticks_to_microsecs(u64 t) { return t; }
u32 diff_sec(u64 a, u64 b) { return (b - a) / 1000000; }
u32 diff_msec(u64 a, u64 b) { return (b - a) / 1000; }
u32 diff_usec(u64 a, u64 b) { return b - a; }

int LWP_CreateThread(lwp_t *t, void *(*entry)(void *), void *arg, void *, u32, u8)
{
    pthread_t p;
    if (pthread_create(&p, NULL, entry, arg))
        return -1;
    *t = (lwp_t)p; // joined only by value
    pthread_detach(p);
    return 0;
}
int LWP_JoinThread(lwp_t, void **) { return 0; }
static pthread_mutex_t locks[16];
static int lockCount = 0;
int LWP_MutexInit(mutex_t *m, bool)
{
    pthread_mutexattr_t a;
    pthread_mutexattr_init(&a);
    pthread_mutexattr_settype(&a, PTHREAD_MUTEX_RECURSIVE);
    pthread_mutex_init(&locks[lockCount], &a);
    *m = lockCount++;
    return 0;
}
int LWP_MutexLock(mutex_t m) { return m < 16 ? pthread_mutex_lock(&locks[m]) : -1; }
int LWP_MutexUnlock(mutex_t m) { return m < 16 ? pthread_mutex_unlock(&locks[m]) : -1; }

void DCFlushRange(void *, u32) {}
s32 CONF_GetAspectRatio(void) { return platform->getVideo()->getScreenWidth() > 640; }
s32 CONF_GetLanguage(void) { return CONF_LANG_ENGLISH; }
s32 CONF_GetProgressiveScan(void) { return 1; }
s32 CONF_GetScreenSaverMode(void) { return 1; }
u32 VIDEO_HaveComponentCable(void) { return 1; }
void VIDEO_SetBlack(bool) {}
s32 IOS_GetVersion(void) { return 58; }
void DI_StopMotor(void) {}
bool DI_CheckDVDSupport(void) { return true; }
u32 __di_check_ahbprot(void) { return 1; }
static bool NoDisc(DISC_INTERFACE *) { return false; }
DISC_INTERFACE __io_wiidvd = { 0, 0, NoDisc, NoDisc, NULL, NoDisc };
s32 WPAD_SetDataFormat(s32, s32) { return 0; }
s32 WPAD_SetIdleTimeout(u32) { return 0; }
s32 WPAD_SetVRes(s32, u32, u32) { return 0; }
void CTRScanPads(void) {}
ctr_state_t ctr;

// ---------------------------------------------------------------- memory
void *_mem2_malloc(u32 size, const int, const char *, int) { return malloc(size); }
void *_mem2_memalign(u8 align, u32 size, const int, const char *, int) { return memalign(align, size); }
void *_mem2_calloc(u32 n, u32 size, const int, const char *, int) { return calloc(n, size); }
void _mem2_free(void *p, const int, const char *, int) { free(p); }
char *_mem2_strdup(const char *s, const int, const char *, int) { return strdup(s); }
bool AddMem2Area(u32, const int) { return true; }
bool RemoveMem2Area(const int) { return true; }
u32 mem2_size(const int) { return 16 * 1024 * 1024; }
}

// ---------------------------------------------------------------- application
bool ExitRequested = false;
bool ShutdownRequested = false;
bool want3DS = false;
bool hide240p = false, hide576p = false;
char loadedFile[MAXPATHLEN] = "";
char loadedDevice[16] = "";
char loadedFileDisplay[128] = "";
char appPath[MAXPATHLEN] = "";
char curTheme[16] = "";
char onlinePLS[256] = "", onlineBNR[256] = "";
bool isDynamic = false;
int cover_fade = 0, forceArtVal = 0;
unsigned guiDelay = 0;
u8 *pos_pic = NULL;
char wiiIP[16] = "192.168.1.20";
char streamtitle[128], streamname[128];
int streamname_changed = 0, streamtitle_changed = 0;

bool SupportedIOS(u32) { return true; }
void SetSleepTimer() {}
void ResetSleepTimer() {}
void CheckSleepTimer() {}
bool InitMPlayer() { return true; }
void ActivateExitThread() {}

bool InitializeNetwork(bool) { return true; }
bool ConnectShare(int, bool) { return false; }
void CloseShare(int) {}
void ReconnectShare(int, bool) {}
bool ConnectFTP(int, bool) { return false; }
void CloseFTP(int) {}
u32 http_request(char *, FILE *, char *, u32, bool) { return 0; }
u32 http_fetch(const char *, const char *, const char *, char *, u32) { return 0; }
int Playlog_Exit(void) { return 0; }
u8 *DecodeJPEG(const u8 *, u32, int *, int *, u8 *, u8, int, int) { return NULL; }

// ---------------------------------------------------------------- the player
extern "C" {
#include "playtree.h"
#include "playtreeparser.h"
#include "stream/url.h"
}
static bool playing = false, paused = false, audioOnly = false;
static double position = 0;

void LoadMPlayerFile() { playing = true; paused = false; position = 191; audioOnly = strstr(loadedFile, ".mp3") != NULL; }
void ResumeMPlayerFile() { LoadMPlayerFile(); }
void StopMPlayerFile() { playing = false; }

extern "C" {
int controlledbygui = 1;
int wii_error = 0;
char wii_error_text[256];
char lavc_missing_video_feature[128];
char meta[4][64] = { "Back In Black", "AC/DC", "Back In Black", "2003" };

bool FindNextFile(bool) { return false; }
void Set576p() {} void Set576pOff() {} void SetDoubleStrike() {} void SetDoubleStrikeOff() {}
void SetVIscale() {} void SetVIscaleback() {} void nightfade_cb() {} void nofade_cb() {}
bool wiiAudioFileLoaded() { return playing && audioOnly; }
bool wiiAudioOnly() { return audioOnly; }
int wiiAudioTrack() { return 0; }
int wiiAudioTracks(int *, char (*)[48], int) { return 0; }
int wiiSubtitleTrack() { return -1; }
int wiiSubtitles(char (*)[48], int) { return 0; }
void wiiFastForward() { position += 30; }
void wiiRewind() { position -= 10; }
void wiiSeekPos(int sec) { position = sec; }
void wiiPause() { paused = !paused; }
bool wiiIsPaused() { return paused; }
bool wiiIsPlaying() { return playing; }
bool wiiIsLive() { return false; }
bool wiiFindRestorePoint(char *, char *) { return false; }
void wiiGetDroppedFrames(char *b) { strcpy(b, ""); }
void wiiGetFPS(char *b) { strcpy(b, ""); }
void wiiGetMemory(char *b) { strcpy(b, ""); }
char *wiiGetMetaTitle() { return meta[0]; }
char *wiiGetMetaArtist() { return meta[1]; }
char *wiiGetMetaAlbum() { return meta[2]; }
char *wiiGetMetaYear() { return meta[3]; }
float wiiGetSpeed() { return 1; }
double wiiGetTimeLength() { return 1299; }
double wiiGetTimePos() { return position; }
void wiiGetTimeDisplay(char *b) { sprintf(b, "00:%02d:%02d / 00:21:39", (int)position / 60, (int)position % 60); }
void wiiGotoGui() {}
void wiiLoadFile(char *filename, char *) { snprintf(loadedFile, MAXPATHLEN, "%s", filename); }
void wiiLoadRestorePoints(char *, int) {}
char *wiiSaveRestorePoints(char *) { return NULL; }
void wiiMainFont() {} void wiiUseAltFont() {}
void wiiSet576p() {} void wiiSetDf() {} void wiiSetDoubleStrike() {} void wiiSetTiledAuto() {}
void wiiSetTiledOFF() {} void wiiSetTiledVar() {} void wiiSetVIscale() {} void wiiSetVidFull() {}
void wiiSetVolNorm() {} void wiiSetVolNorm0() {} void wiiSetVolume(int) {} void wiiSpecialLoops(int) {}
void wiiWantPicture(bool) {}

// playlists are not parsed
play_tree_t *parse_playlist_file(char *) { return NULL; }
void play_tree_free(play_tree_t *, int) {}
play_tree_iter_t *pt_iter_create(play_tree_t **, struct m_config *) { return NULL; }
void pt_iter_destroy(play_tree_iter_t **) {}
void url_escape_string(char *out, const char *in) { strcpy(out, in); }
void url_unescape_string(char *out, const char *in) { strcpy(out, in); }
}

// ---------------------------------------------------------------- YouTube (offline)
int YouTubeSearch(const char *, const char *, const char *, YtItem *, int, char *, size_t) { return 0; }
int YouTubeBrowse(const char *, const char *, YtItem *, int) { return 0; }
int YouTubePlaylist(const char *, YtItem *, int) { return 0; }
int YouTubeSuggest(const char *, char (*)[96], int) { return 0; }
int YouTubeCaptionCount() { return 0; }
int YouTubeCaptionSerial() { return 0; }
const char *YouTubeCaptionName(int) { return ""; }
int YouTubeQuality() { return 360; }
int YouTubeHeight() { return 360; }
int YouTubeAudioCount() { return 0; }
const char *YouTubeAudioName(int) { return ""; }
int YouTubeAudioPlaying() { return 0; }
void YouTubeRiiTubeUrl(const char *, char *url, size_t size) { if (size) url[0] = 0; }
int RiiTubeSearch(const char *, const char *, YtItem *, int, char *, size_t) { return 0; }
bool YouTubeUseRiiTube() { return false; }
void YouTubeSetRiiTube(bool) {}
void YtSearchParams(int, int, int, int, char *out, size_t size) { if (size) out[0] = 0; }

int main()
{
    platform = new HostPlatform();
    platform->init(PlatformConfig());
    screenwidth = platform->getVideo()->getScreenWidth();
    screenheight = platform->getVideo()->getScreenHeight();
    InitBrowser();
    SetupPads();
    DefaultSettings();
    snprintf(appPath, MAXPATHLEN, "%s/wiimc", getenv("HOME"));
    InitImageDecoder();
    InitFont(font_ttf, font_ttf_size);
    StartWorkerThread();
    WiiMenu();
    return 0;
}
