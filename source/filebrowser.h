/****************************************************************************
 * WiiMC
 * Tantric 2009-2012
 *
 * filebrowser.h
 *
 * Generic file routines - reading, writing, browsing
 ****************************************************************************/

#ifndef _FILEBROWSER_H_
#define _FILEBROWSER_H_

#include <unistd.h>
#include <gccore.h>
#include <sys/param.h>

#define MAXJOLIET           255

enum
{
    TYPE_FILE,
    TYPE_FOLDER,
    TYPE_PLAYLIST,
    TYPE_SEARCH,
    TYPE_YOUTUBE // opens the YouTube screen
};

#define MAX_BROWSER_SIZE    10000

// an entry of the on-screen browser
typedef struct
{
    int type; // TYPE_FILE, TYPE_FOLDER, TYPE_PLAYLIST, TYPE_SEARCH, TYPE_YOUTUBE
    char *file; // full filename
    char *display; // name for browser display
    char *xml; // name for xml data
    char *image;
    char *tunein;
    int icon; // icon to display
} BROWSERENTRY;

typedef struct
{
    char dir[MAXPATHLEN]; // directory path of browserList
    int menu; // current menu area
    char lastdir[MAXPATHLEN]; // last browsed directory
    int numEntries; // number of entries in browserList
    int selIndex; // currently selected index of browserList
    int pageIndex; // starting index of page display
    int listing; // changes each time browserList is emptied
} BROWSERINFO;

// an entry of the music playlist, video queue, online media and subtitle lists
typedef struct _lentry
{
    int type;
    char *file; // full filename
    char *url; // address
    char *display; // name for display
    char *image;
    char *tunein;
    int pos;
    _lentry *next;
    _lentry *prior;
} LISTENTRY;

typedef struct
{
    int numEntries;
    LISTENTRY *selIndex; // currently selected entry
    LISTENTRY *first;
    LISTENTRY *last;
} ENTRYLIST;

enum
{
    ICON_NONE,
    ICON_FOLDER,
    ICON_FOLDER_CHECKED,
    ICON_FILE,
    ICON_FILE_CHECKED,
    ICON_CHECK,
    ICON_PLAY,
    ICON_SD,
    ICON_USB,
    ICON_DVD,
    ICON_SMB,
    ICON_FTP
};

extern bool browserDeviceListChanged;
extern volatile uint32_t removedDeviceMask;

extern BROWSERINFO browser;
extern BROWSERENTRY *browserList;
extern ENTRYLIST browserSubs;
extern ENTRYLIST browserVideos;
extern ENTRYLIST browserMusic;
extern ENTRYLIST browserOnlineMedia;

bool InitBrowser(); // call once MEM2_BROWSER exists
void ResetFiles();
void ResetVideos();
void ResetMusic();
void ResetOnlineMedia();
BROWSERENTRY* NewBrowserEntry(int index);
BROWSERENTRY* AddEntryFiles();
LISTENTRY* AddEntrySubs();
LISTENTRY* AddEntryVideos();
LISTENTRY* AddEntryMusic();
LISTENTRY* AddEntryOnlineMedia();
void FreeBrowserEntry(BROWSERENTRY *entry);
void DeleteEntryFiles(BROWSERENTRY *entry);
void DeleteEntrySubs(LISTENTRY *entry);
void DeleteEntryVideos(LISTENTRY *entry);
void DeleteEntryMusic(LISTENTRY *entry);
void DeleteEntryOnlineMedia(LISTENTRY *entry);
void SortEntryList(ENTRYLIST *list, int ( * comparator ) ( const void *, const void * ) );

void BrowserHistoryStore(char *path);
const char * BrowserHistoryRetrieve();
void BrowserHistoryDiscard();
void PopulateVideoPlaylist();
int BrowserChangeFolder(bool updateDir = true);
int BrowseDevice();
void GetDisplay(BROWSERENTRY *entry, char *buf, int buflen);

#endif
