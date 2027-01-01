/****************************************************************************
 * WiiMC
 * Tantric 2009-2012
 *
 * filebrowser.cpp
 *
 * Generic file routines - reading, writing, browsing
 ***************************************************************************/

#include <gccore.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <wiiuse/wpad.h>
#include <sys/dir.h>
#include <string>
#include <vector>
using namespace std;

#include "filebrowser.h"
#include "wiimc.h"
#include "menu.h"
#include "fileop.h"
#include "networkop.h"
#include "settings.h"
#include "utils/mem2_manager.h"
#include "utils/gettext.h"
#include "drivers/Platform.h"
#include "drivers/FileSystemDriver.h"

bool browserDeviceListChanged = false;
volatile uint32_t removedDeviceMask = 0;
BROWSERINFO browser;
BROWSERENTRY *browserList = NULL; // MAX_BROWSER_SIZE entries
ENTRYLIST browserSubs;
ENTRYLIST browserVideos;
ENTRYLIST browserMusic;
ENTRYLIST browserOnlineMedia;

static std::vector<std::string> browserHistory; // browser.dir history - for nested playlists

bool InitBrowser()
{
    browserList = (BROWSERENTRY *)mem2_calloc(MAX_BROWSER_SIZE, sizeof(BROWSERENTRY), MEM2_BROWSER);
    return browserList != NULL;
}

void FreeBrowserEntry(BROWSERENTRY *entry)
{
    mem2_free(entry->file, MEM2_BROWSER);
    mem2_free(entry->display, MEM2_BROWSER);
    mem2_free(entry->xml, MEM2_BROWSER);
    mem2_free(entry->image, MEM2_BROWSER);
    mem2_free(entry->tunein, MEM2_BROWSER);
    memset(entry, 0, sizeof(BROWSERENTRY));
}

static void FreeListEntry(LISTENTRY *entry)
{
    mem2_free(entry->file, MEM2_BROWSER);
    mem2_free(entry->url, MEM2_BROWSER);
    mem2_free(entry->display, MEM2_BROWSER);
    mem2_free(entry->image, MEM2_BROWSER);
    mem2_free(entry->tunein, MEM2_BROWSER);
    mem2_free(entry, MEM2_BROWSER);
}

/****************************************************************************
 * ResetList
 * Frees a list
 ***************************************************************************/
static void ResetList(ENTRYLIST *list)
{
    LISTENTRY *i = list->first;

    while(i)
    {
        LISTENTRY *n = i->next;
        FreeListEntry(i);
        i = n;
    }
    memset(list, 0, sizeof(ENTRYLIST));
}

void SortEntryList(ENTRYLIST *list, int ( * comparator ) ( const void *, const void * ) )
{
    /* preform a bubble sort on the list */
    LISTENTRY *a = NULL;
    LISTENTRY *b = NULL;
    LISTENTRY *e = NULL;
    LISTENTRY *tmp = NULL;
    LISTENTRY *tmp2 = NULL;
    LISTENTRY *head = list->first;
    LISTENTRY *tail = list->last;
    int pos;
    if(!head) return;
    /*  tmp2 <-> a <-> b <-> tmp */
    while(e != head->next)
    {
        a = head;
        b = a->next;
        while(a != e)
        {
            if(comparator(a,b)>0)
            {
                pos=a->pos;
                tmp = b->next;
                tmp2 = a->prior;
                b->next = a;
                b->prior = tmp2;
                if(tmp2) tmp2->next = b;
                a->next = tmp;
                a->prior = b;
                if(tmp) tmp->prior = a;
                if(!tmp2) head = b;
                if(!tmp) tail = a;
                a->pos=b->pos;
                b->pos=pos;
            }
            else
            {
                a = a->next;
            }
            b = a->next;
            if(b == e) e = a;
        }
    }
    list->first = head;
    list->last = tail;
}

void ResetFiles()
{
    ResetList(&browserSubs);

    for(int i=0; i < browser.numEntries; i++)
        FreeBrowserEntry(&browserList[i]);

    browser.numEntries = 0;
    browser.selIndex = 0;
    browser.pageIndex = 0;
    browser.listing++;
}

void ResetVideos() { ResetList(&browserVideos); }
void ResetMusic() { ResetList(&browserMusic); }
void ResetOnlineMedia() { ResetList(&browserOnlineMedia); }

/****************************************************************************
 * NewBrowserEntry
 *
 * Returns the cleared entry at index, without counting it in numEntries, or
 * NULL when there is no room for it
 ***************************************************************************/
BROWSERENTRY *NewBrowserEntry(int index)
{
    if(index >= MAX_BROWSER_SIZE || mem2_size(MEM2_BROWSER) < 8192)
        return NULL;

    memset(&browserList[index], 0, sizeof(BROWSERENTRY));
    return &browserList[index];
}

BROWSERENTRY *AddEntryFiles()
{
    BROWSERENTRY *entry = NewBrowserEntry(browser.numEntries);

    if(entry)
        browser.numEntries++;

    return entry;
}

static LISTENTRY *AddEntry(ENTRYLIST *list)
{
    if(mem2_size(MEM2_BROWSER) < 8192)
        return NULL;

    LISTENTRY *entry = (LISTENTRY *)mem2_calloc(1, sizeof(LISTENTRY), MEM2_BROWSER);

    if(!entry)
        return NULL;

    if(list->last == NULL)
        list->first = entry;
    else
        list->last->next = entry;

    entry->prior = list->last;
    list->last = entry;
    entry->pos = list->numEntries;
    list->numEntries++;
    return entry;
}

LISTENTRY * AddEntrySubs() { return AddEntry(&browserSubs); }
LISTENTRY * AddEntryVideos() { return AddEntry(&browserVideos); }
LISTENTRY * AddEntryMusic() { return AddEntry(&browserMusic); }
LISTENTRY * AddEntryOnlineMedia() { return AddEntry(&browserOnlineMedia); }

void DeleteEntryFiles(BROWSERENTRY *entry)
{
    if(!entry)
        return;

    int index = entry - browserList;

    FreeBrowserEntry(entry);
    browser.numEntries--;
    memmove(entry, entry + 1, (browser.numEntries - index) * sizeof(BROWSERENTRY));
    memset(&browserList[browser.numEntries], 0, sizeof(BROWSERENTRY));
}

static void DeleteEntry(ENTRYLIST *list, LISTENTRY *entry)
{
    if(!entry)
        return;

    if(entry->prior)
        entry->prior->next = entry->next;
    else
        list->first = entry->next;

    if(entry->next)
        entry->next->prior = entry->prior;
    else
        list->last = entry->prior;

    if(list->selIndex == entry)
        list->selIndex = NULL;

    list->numEntries--;
    FreeListEntry(entry);
}

void DeleteEntrySubs(LISTENTRY *entry) { DeleteEntry(&browserSubs, entry); }
void DeleteEntryVideos(LISTENTRY *entry) { DeleteEntry(&browserVideos, entry); }
void DeleteEntryMusic(LISTENTRY *entry) { DeleteEntry(&browserMusic, entry); }
void DeleteEntryOnlineMedia(LISTENTRY *entry) { DeleteEntry(&browserOnlineMedia, entry); }

static LISTENTRY *sub_list;

extern "C" {

void BrowserGetSubInit()
{
    sub_list=browserSubs.first;
}

char * BrowserGetSub(char *filename)
{
    if(!sub_list || !sub_list->file)
        return NULL;

    strcpy(filename,sub_list->file);
    sub_list=sub_list->next;

    return filename;
}

int BrowserFindSub(char *path)
{
    if(!path || path[0] == 0)
        return 0;

    LISTENTRY *i;
    i = browserSubs.first;
    while(i)
    {
        if (strcasecmp(i->file, path) == 0)
            return 1;
        i=i->next;
    }

    return 0;
}

}

void BrowserHistoryStore(char *path)
{
    string newStr(path);
    browserHistory.push_back(newStr);
}

const char * BrowserHistoryRetrieve()
{
    if(browserHistory.empty())
        return "";

    return browserHistory.back().c_str();
}

void BrowserHistoryDiscard()
{
    if(browserHistory.empty())
        return;

    browserHistory.pop_back();
}

void BrowserHistoryClear()
{
    if(browserHistory.empty())
        return;

    browserHistory.clear();
}

void PopulateVideoPlaylist()
{
    if(!WiiSettings.autoPlayNextVideo)
        return;

    char tmp[MAXPATHLEN];

    for(int n=0; n < browser.numEntries; n++)
    {
        BROWSERENTRY *i = &browserList[n];

        if(!i->file || i->type != TYPE_FILE) //|| strncmp(i->file, "http://www.youtube.com", 22) == 0)
            continue;

        LISTENTRY *entry = AddEntryVideos();
        if(!entry)
            break;

        GetFullPath(i, tmp);
        entry->file = mem2_strdup(tmp, MEM2_BROWSER);
        if(!entry->file) // no mem
        {
            DeleteEntryVideos(entry);
            break;
        }
        if(browser.selIndex == n) browserVideos.selIndex = entry;
    }
    if(browserVideos.selIndex) browserVideos.selIndex = browserVideos.selIndex->next;
}

/****************************************************************************
 * UpdateDirName()
 * Update curent directory name for file browser
 ***************************************************************************/
static int UpdateDirName()
{
    if(browser.numEntries == 0)
        return 1;

    BROWSERENTRY *selected = &browserList[browser.selIndex];

    // we are in a playlist, and have nowhere to go back to but the device listing
    if(browser.selIndex == 0 && (!selected->file || strlen(selected->file) == 0))
    {
        browser.dir[0] = 0;
        BrowserHistoryClear();
        return 1;
    }

    // exiting a playlist - return to specified location
    if(browser.selIndex == 0 && selected->file[0] != '.' && browser.dir[0] != 0)
    {
        strcpy(browser.lastdir, browser.dir);
        strcpy(browser.dir, selected->file);
        BrowserHistoryDiscard();
        return 1;
    }

    // something went wrong, let's reset everything
    if(!selected->file)
    {
        browser.dir[0] = 0;
        BrowserHistoryClear();
        return 1;
    }

    // entering a playlist - this is handled when the playlist is parsed
    if(selected->type == TYPE_PLAYLIST ||
        IsHttpUrl(selected->file))
    {
        BrowserHistoryStore(browser.dir);
        GetFullPath(selected, browser.dir);
        return 1;
    }

    // current directory doesn't change
    if (strcmp(selected->file,".") == 0)
    {
        return 0;
    }
    // go up to parent directory
    else if (strcmp(selected->file,"..") == 0)
    {
        // already at the top level
        if(IsDeviceRoot(browser.dir))
        {
            strcpy(browser.lastdir, browser.dir);
            browser.lastdir[strlen(browser.lastdir)-1] = 0; // strip trailing slash
            browser.dir[0] = 0; // remove device - we are going to the device listing screen
        }
        else
        {
            // determine last subdirectory namelength
            int size = strlen(browser.dir);
            browser.dir[--size] = 0; // remove trailing slash
            char *test = strrchr(browser.dir,'/');

            if(test == NULL)
            {
                strcpy(browser.lastdir, browser.dir);
                browser.dir[0] = 0;
            }
            else
            {
                strcpy(browser.lastdir, ++test); // record last folder
                *test = 0; // remove last subdirectory name
            }
        }
        return 1;
    }

    if(menuCurrent != MENU_BROWSE_ONLINEMEDIA && browser.dir[0] == 0)
    {
        // try to switch to device
        if(!ChangeInterface(selected->file, NOTSILENT))
            return -1;
    }

    // Open directory

    // test new directory namelength
    if ((strlen(browser.dir)+1+strlen(selected->file)) < MAXPATHLEN)
    {
        if(selected->type != TYPE_PLAYLIST)
        {
            // update current directory name
            size_t len = strlen(browser.dir);
            snprintf(browser.dir + len, MAXPATHLEN - len, "%s/", selected->file);
        }
        return 1;
    }
    else
    {
        ErrorPrompt("Directory name is too long!");
        return -1;
    }
}

/****************************************************************************
 * AddDeviceListing
 *
 * The storage devices of the "choose a device" listing, from the platform's
 * FileSystemDriver.
 ***************************************************************************/
static void AddDeviceListing()
{
    StorageDevice devices[MAX_STORAGE_DEVICES];
    int count = platform->getFileSystem()->enumerateStorageDevices(devices);

    for(int d = 0; d < count; d++)
    {
        StorageDevice & dev = devices[d];
        int icon = ICON_USB;
        const char *kind = "USB";

        if(dev.id == DEVICE_SMB)
            continue; // WiiMC lists its own sites
        else if(dev.id == DEVICE_DVD)
        {
            if(WiiSettings.dvdDisabled || !DVDInserted())
                continue;
            icon = ICON_DVD;
        }
        else if(!platform->getFileSystem()->isDevicePresent(dev.id))
            continue;
        else if(dev.id == DEVICE_SD)
        {
            icon = ICON_SD;
            kind = "SD";
        }

        BROWSERENTRY *entry = AddEntryFiles();
        if(!entry)
            break;

        char tmp[64];

        snprintf(tmp, sizeof(tmp), "%s", dev.prefix);
        tmp[strlen(tmp)-1] = 0; // the browser adds the '/' on entry
        entry->file = mem2_strdup(tmp, MEM2_BROWSER);

        if(dev.volumeLabel[0] != 0)
            snprintf(tmp, sizeof(tmp), "%s - %s", gettext(kind), dev.volumeLabel);
        else
            snprintf(tmp, sizeof(tmp), "%s", gettext(dev.name));

        entry->display = mem2_strdup(tmp, MEM2_BROWSER);
        entry->type = TYPE_FOLDER; // flag this as a dir
        entry->icon = icon;
    }
}

/****************************************************************************
 * BrowserChangeFolder
 *
 * Update current directory and set new entry list if directory has changed
 ***************************************************************************/
int BrowserChangeFolder(bool updateDir)
{
    if(updateDir && !UpdateDirName())
        return -1;

    if(!(menuCurrent == MENU_BROWSE_ONLINEMEDIA && IsOnlineMediaPath(browser.dir)))
        CleanupPath(browser.dir);

    HaltParseThread();

    bool isPlaylist = false;

    if(browser.dir[0] != 0)
    {
        bool mounted = ChangeInterface(browser.dir, NOTSILENT);
        if(mounted)
        {
            char ext[7];
            GetExt(browser.dir, ext);
            isPlaylist = IsPlaylistExt(ext);
        }
        else if(menuCurrent != MENU_BROWSE_ONLINEMEDIA)
        {
            browser.dir[0] = 0;
        }
    }

    if(isPlaylist || (strlen(browser.dir) > 10 && IsHttpUrl(browser.dir)))
    {
        int res = ParsePlaylistFile();

        if(res > 0)
        {
            UpdateBrowser();
            return browser.numEntries;
        }

        // parsing failed - setup last browser dir
        strcpy(browser.dir, BrowserHistoryRetrieve());
        BrowserHistoryDiscard();

        if(browser.numEntries > 0) // parsing failed, but we held onto the last listing
        {
            UpdateBrowser();
            return res; // so we can return without any more work required
        }
    }

    ResetFiles();

    if(menuCurrent == MENU_BROWSE_ONLINEMEDIA)
        return ParseOnlineMedia();

    if(browser.dir[0] != 0)
        ParseDirectory();

    if(browser.numEntries > 0)
    {
        UpdateBrowser();
        return browser.numEntries;
    }

    browser.dir[0] = 0;

    int i;
    char tmp[200];

    AddDeviceListing();

    for(i=0; i < MAX_SHARES; i++)
    {
        if(WiiSettings.smbConf[i].share[0] != 0)
        {
            BROWSERENTRY *entry;
            entry=AddEntryFiles();
            if(!entry)
                break;

            snprintf(tmp, sizeof(tmp), "smb%d:", i+1);
            entry->file = mem2_strdup(tmp, MEM2_BROWSER);

            if(WiiSettings.smbConf[i].displayname[0] != 0)
                snprintf(tmp, sizeof(tmp), "%s", WiiSettings.smbConf[i].displayname);
            else
                snprintf(tmp, sizeof(tmp), "%s", WiiSettings.smbConf[i].share);

            entry->display = mem2_strdup(tmp, MEM2_BROWSER);
            entry->type = TYPE_FOLDER; // flag this as a dir
            entry->icon = ICON_SMB;
        }
    }

    for(i=0; i < MAX_SHARES; i++)
    {
        if(WiiSettings.ftpConf[i].ip[0] != 0)
        {
            BROWSERENTRY *entry;
            entry=AddEntryFiles();
            if(!entry)
                break;

            snprintf(tmp, sizeof(tmp), "ftp%d:", i+1);
            entry->file = mem2_strdup(tmp, MEM2_BROWSER);

            if(WiiSettings.ftpConf[i].displayname[0] != 0)
                snprintf(tmp, sizeof(tmp), "%s", WiiSettings.ftpConf[i].displayname);
            else
                snprintf(tmp, sizeof(tmp), "%s@%s/%s", WiiSettings.ftpConf[i].user, WiiSettings.ftpConf[i].ip, WiiSettings.ftpConf[i].folder);

            entry->display = mem2_strdup(tmp, MEM2_BROWSER);
            entry->type = TYPE_FOLDER; // flag this as a dir
            entry->icon = ICON_FTP;
        }
    }
    if(browser.lastdir[0] != 0)
        FindDirectory(); // try to find and select the last directory

    UpdateBrowser();
    return browser.numEntries;
}

void GetDisplay(BROWSERENTRY *entry, char *buf, int buflen)
{
    buf[0] = 0;

    if(entry->display)
    {
        snprintf(buf, buflen, "%s", entry->display);
        return;
    }
    snprintf(buf, buflen, "%s", entry->file);

    if(WiiSettings.hideExtensions)
        StripExt(buf);
}
