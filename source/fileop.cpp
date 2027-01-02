/****************************************************************************
 * WiiMC
 * Tantric 2009-2012
 *
 * fileop.cpp
 * File operations
 ***************************************************************************/

#include <gccore.h>
#include <stdio.h>
#include <stdlib.h>
#include <ctype.h>
#include <string.h>
#include <malloc.h>
#include <ogcsys.h>
#include <dirent.h>
#include <sys/stat.h>
#include <errno.h>

#include <di/di.h>
#include <ogc/disc_io.h>
#include <ogc/machine/processor.h>

extern "C" {
#include "playtree.h"
#include "stream/url.h"
#include "libdvdcss/libdvdcss.h"
}

#include "wiimc.h"
#include "mplayersupport.h"
#include "fileop.h"
#include <ogc/lwp_watchdog.h>
#include "utils/mem2_manager.h"
#include "networkop.h"
#include "menu.h"
#include "filebrowser.h"
#include "settings.h"
#include "musicplaylist.h"
#include "libgui/Gui.h"
#include "utils/http.h"
#include "utils/gettext.h"
#include "worker.h"
#include "drivers/Platform.h"
#include "drivers/FileSystemDriver.h"
#include "drivers/Thread.h"
#include "drivers/Mutex.h"
#include "drivers/Time.h"
#include "drivers/ogc/wii/WiiUsbMulti.h"

#define PARSE_FIRST_BATCH   20
#define PARSE_BATCH_SIZE    100

extern "C" u32 __di_check_ahbprot(void);

#define THREAD_SLEEP 100

u64 dvdLastUsed = 0;
static bool dvdInserted = false; // as last seen by the device thread

// folder parsing, finished off by the worker thread
static Mutex & ParseLock() { static Mutex m; return m; }
static DIR *dirHandle = NULL;
static volatile bool parseHalt = true;
static bool parseBackground = false; // protected by ParseLock() - the worker is finishing a scan ParseDirectory() started
int findLoadedFile = 0;
bool selectLoadedFile = false;
bool foundArt = false;

static Thread deviceThread;
static bool deviceCheckingArmed = false;    // ArmDeviceChecking() called, StopDeviceChecking() not yet
static bool deviceCheckingRunning = false;  // the thread has actually been started
static bool deviceCheckingAbandoned = false; // StopDeviceChecking() gave up waiting: the thread is stuck in the OS and exits on its own - see ReapDeviceThread()
static volatile bool deviceThreadExited = false; // set by devicecallback as its very last act; accessed with __atomic_*
static Ticks deviceCheckingArmedAt = 0;
#define DEVICE_CHECK_ARM_DELAY_MS 5000 // let the browser's own boot work (mount/parse/preview) go first
#define DEVICE_THREAD_STOP_TIMEOUT_MS 1000 // longest StopDeviceChecking() waits for the thread

#define DEVICE_THREAD_STACKSIZE (8 * 1024)
static void * devicecallback(void *);

/****************************************************************************
 * ArmDeviceChecking / UpdateDeviceCheckingArm / StopDeviceChecking
 ***************************************************************************/
void ArmDeviceChecking()
{
    deviceCheckingArmed = true;
    deviceCheckingArmedAt = SystemTime::now();
}

/****************************************************************************
 * ReapDeviceThread
 *
 * Collects a device thread that an earlier StopDeviceChecking() gave up on,
 * once it has finally finished
 ***************************************************************************/
static void ReapDeviceThread()
{
    if(deviceCheckingAbandoned && __atomic_load_n(&deviceThreadExited, __ATOMIC_ACQUIRE))
    {
        deviceThread.join(); // returns at once - the thread has exited
        deviceCheckingRunning = false;
        deviceCheckingAbandoned = false;
    }
}

void UpdateDeviceCheckingArm()
{
    ReapDeviceThread();

    if(!deviceCheckingArmed || deviceCheckingRunning)
        return;

    if(SystemTime::diffMillisecs(deviceCheckingArmedAt, SystemTime::now()) < DEVICE_CHECK_ARM_DELAY_MS)
        return;

    if(platform->getFileSystem()->hasRemovableStorageDevices())
    {
        __atomic_store_n(&deviceThreadExited, false, __ATOMIC_RELEASE);
        deviceThread.start(devicecallback, nullptr, DEVICE_THREAD_STACKSIZE, ThreadPriority::Low);
        deviceCheckingRunning = true;
    }

    deviceCheckingArmed = false; // armed once per StopDeviceChecking(); either started above, or nothing to check
}

/****************************************************************************
 * RequestStopDeviceChecking
 *
 * First half of leaving the screen: asks the device thread to stop and returns at once, so it
 * can finish whatever poll it is in the middle of (a USB mount can take seconds) while the
 * caller does its own leaving work. StopDeviceChecking() is the second half, and by then the
 * thread has normally already exited. Safe to call more than once, and when nothing is running.
 ***************************************************************************/
void RequestStopDeviceChecking()
{
    deviceCheckingArmed = false; // and don't start another one meanwhile

    if(deviceCheckingRunning)
        deviceThread.requestStop();
}

void StopDeviceChecking()
{
    deviceCheckingArmed = false;

    ReapDeviceThread();

    if(!deviceCheckingRunning)
        return;

    deviceThread.requestStop();

    // A poll can get stuck inside the OS (USB). Normally the thread notices the stop within a poll or one
    // 100 ms nap - but leaving the screen must never wait on it forever.
    for(unsigned waited = 0; waited < DEVICE_THREAD_STOP_TIMEOUT_MS && !__atomic_load_n(&deviceThreadExited, __ATOMIC_ACQUIRE); waited += 5)
        usleep(5000);

    if(__atomic_load_n(&deviceThreadExited, __ATOMIC_ACQUIRE))
    {
        deviceThread.join();
        deviceCheckingRunning = false;
    }
    else
    {
        deviceCheckingAbandoned = true; // still running: no new thread is started until ReapDeviceThread() collects this one
    }
}

static void PollDVD();

/****************************************************************************
 * devicecallback
 *
 * This checks our devices for changes (SD/USB/DVD removed).
 ***************************************************************************/
static void * devicecallback(void *)
{
    while (!deviceThread.stopRequested())
    {
        int removed[MAX_STORAGE_DEVICES];
        int removedCount = 0;
        bool deviceListChanged = false;

        platform->getFileSystem()->pollStorageDevices(removed, removedCount, deviceListChanged);

        if(removedCount > 0)
        {
            parseHalt = true; // abort any in-progress dir parse if a device it's using just disappeared

            for(int i = 0; i < removedCount; i++)
            {
                if(removed[i] >= 0 && removed[i] < 32)
                    __atomic_fetch_or(&removedDeviceMask, (1u << removed[i]), __ATOMIC_RELAXED);
            }
        }

        PollDVD();

        if(deviceListChanged)
            browserDeviceListChanged = true; // signal the menu loop to refresh the device listing if it's on screen

        // 3 sec between checks (in 100ms steps, so a stop request is still noticed quickly)
        for(int i = 0; i < 30 && !deviceThread.stopRequested(); i++)
            usleep(100000);
    }
    __atomic_store_n(&deviceThreadExited, true, __ATOMIC_RELEASE);
    return nullptr;
}

/****************************************************************************
 * PollDVD
 *
 * The driver leaves the drive alone until something mounts it, so the device
 * thread watches for a disc going in or out, and stops an idle motor.
 ***************************************************************************/
static void PollDVD()
{
    FileSystemDriver *fs = platform->getFileSystem();
    bool inserted = !WiiSettings.dvdDisabled && __io_wiidvd.isInserted(&__io_wiidvd);

    if(inserted != dvdInserted)
    {
        dvdInserted = inserted;

        if(!inserted)
        {
            dvdLastUsed = 0;
            fs->invalidateStorageDevice(DEVICE_DVD);
            __atomic_fetch_or(&removedDeviceMask, (1u << DEVICE_DVD), __ATOMIC_RELAXED);
        }
        browserDeviceListChanged = true;
    }
    else if(inserted && dvdLastUsed && diff_sec(dvdLastUsed, gettime()) > 60)
    {
        DI_StopMotor();
        dvdLastUsed = 0;
        fs->invalidateStorageDevice(DEVICE_DVD); // mounted again when needed
    }
}

bool DVDInserted()
{
    return dvdInserted;
}

/****************************************************************************
 * HaltParseThread
 *
 * Stops the background scan of a directory (the worker finishing a listing
 * that ParseDirectory() started) and returns once the worker is not in the
 * middle of a batch, so the caller may go on to reset or refill the browser.
 *
 * ParseLock() is only ever held for a batch or a short step of
 * ParseDirectory(), never while waiting for the user or the GUI.
 ***************************************************************************/
void HaltParseThread()
{
    MutexLock guard(ParseLock());

    if(parseBackground)
        parseHalt = true;
}

/****************************************************************************
 * CopyEntryArt / SetEntryImage
 *
 * The thumbnail thread works on copies of an entry's artwork paths, as a
 * scan still running moves entries as it sorts them. The entry is found
 * again by its file name pointer, which moves with it.
 ***************************************************************************/
const char *CopyEntryArt(BROWSERENTRY *entry, char *image, char *xml, size_t size)
{
    MutexLock guard(ParseLock());

    image[0] = 0;
    xml[0] = 0;

    if(!entry)
        return NULL;

    if(entry->image)
        strlcpy(image, entry->image, size);
    if(entry->xml)
        strlcpy(xml, entry->xml, size);

    return entry->file;
}

void SetEntryImage(const char *file, const char *image)
{
    MutexLock guard(ParseLock());

    for(int i = 0; i < browser.numEntries; i++)
    {
        if(browserList[i].file != file)
            continue;

        mem2_free(browserList[i].image, MEM2_BROWSER);
        browserList[i].image = mem2_strdup(image, MEM2_BROWSER);
        break;
    }
}

extern "C" {
void SetLastDVDMotorTime()
{
    if(dvdLastUsed)
        dvdLastUsed = gettime();
}

bool StartDVDMotor()
{
    if(!__io_wiidvd.isInserted(&__io_wiidvd))
        return false;

    if(dvdLastUsed)
        return true;

    platform->getFileSystem()->invalidateStorageDevice(DEVICE_DVD);

    if(platform->getFileSystem()->mountStorageDevice(DEVICE_DVD) == MountResult::Success)
    {
        dvdLastUsed = gettime();
        return true;
    }
    return false;
}

// keeps USB drives from spinning down; a slot with no drive just fails
bool WakeupUSB()
{
    static u8 buf[4096] ATTRIBUTE_ALIGN (32);
    bool awake = false;

    for(int i=0; i < WII_USB_MAX_DEVICES; i++)
    {
        DISC_INTERFACE *disc = WiiUsbMulti::getInterface(i);

        if(disc->readSectors(disc, 0, 1, buf))
            awake = true;
    }
    return awake;
}
}

bool IsDeviceRoot(char * path)
{
    if(path == nullptr || path[0] == 0)
        return false;

    for(int device = 0; device < DEVICE_LENGTH; device++) {
        const char * mountPath = platform->getFileSystem()->getMountPath(device);
        if(mountPath != nullptr && mountPath[0] != 0 && strcmp(path, mountPath) == 0)
            return true;
    }

    // "dvd:/" before it is mounted, "smb1:/" and "ftp1:/"
    return strcmp(path, "dvd:/") == 0 ||
        (strlen(path) == 6 && ShareNumber(path) > 0 &&
        (strncmp(path, "smb", 3) == 0 || strncmp(path, "ftp", 3) == 0));
}

bool IsOnlineMediaPath(char *path)
{
    int filepathLen;

    int dirLen = strlen(path);

    if(dirLen < 2 || path[dirLen-1] != '/')
        return false;

    LISTENTRY *i;
    i=browserOnlineMedia.first;
    while(i!=NULL)
    {
        if(i->file)
        {
            filepathLen = strlen(i->file);
            if(filepathLen >= dirLen && strncmp(path, i->file, dirLen) == 0)
                return true;
        }
        i=i->next;
    }

    return false;
}

/****************************************************************************
 * CleanupPath()
 * Cleans up the filepath
 * Replaces \ with /
 * Removes double //
 * Removes ../
 ***************************************************************************/
void CleanupPath(char * path)
{
    if(!path || path[0] == 0)
        return;

    UpdateDeviceName(path);

    int device = -1;

    // path is invalid - wipe it
    if(!FindDevice(path, &device))
    {
        path[0] = 0;
        return;
    }

    if(IsAllowedProtocol(path))
    {
        char *c = strchr(path, ':');
        c += 2;
        if(strchr(c, '/') == NULL)
             strcat(path, "/"); // should be at least one / in URL
        return;
    }

    int pathlen = strlen(path);
    int i, j = 0;
    for(i=0; i < pathlen && i < MAXPATHLEN; i++)
    {
        if(path[i] == '\\')
            path[i] = '/';

        if(j == 0 || !(path[j-1] == '/' && path[i] == '/'))
            path[j++] = path[i];
    }

    // Remove ../
    if(strstr(path, "../"))
    {
        int total=0;
        int parentCount=0;
        int dirCount=0;
        int firstParent=0;

        // tokenize
        char buffer[2048];
        char *pathPtr = buffer;
        char *pathArray[20];
        char *tok = strtok(path, "/");

        while (tok != NULL)
        {
            if(total == 20)
            {
                path[0] = 0;
                return;
            }

            pathArray[total] = pathPtr;
            pathPtr += strlen(tok)+1;

            if(!pathArray[total])
            {
                path[0] = 0;
                return;
            }

            strcpy(pathArray[total], tok);
            total++;
            tok = strtok(NULL,"/");
        }

        // count ..
        for(i=0; i < total; i++)
        {
            if(strcmp(pathArray[i], "..") == 0)
            {
                if(parentCount == 0)
                    firstParent = i;
                parentCount++;
            }
        }

        dirCount = total - parentCount - 2;

        if(parentCount > dirCount)
        {
            path[0] = 0;
            return;
        }

        sprintf(path, "%s/", pathArray[0]);

        for(i=1; i < total-1; i++)
        {
            if(i > (firstParent - parentCount - 1) && i < (firstParent + parentCount))
                continue;

            strcat(path, pathArray[i]);
            strcat(path, "/");
        }

        strcat(path, pathArray[total-1]);
    }

    char ext[7];
    GetExt(path, ext);

    if(ext[0] == 0 && path[j-1] != '/')
        path[j++] = '/'; // add trailing slash

    path[j] = 0;
}

char *GetPartitionLabel(char *path)
{
    // one per device, as both the parse and MPlayer threads ask
    static char labels[DEVICE_LENGTH][16];
    int device;

    if(!FindDevice(path, &device))
        return NULL;

    if(device != DEVICE_SD && device != DEVICE_USB &&
        device != DEVICE_USB2 && device != DEVICE_USB3)
        return NULL;

    StorageDevice devices[MAX_STORAGE_DEVICES];
    int count = platform->getFileSystem()->enumerateStorageDevices(devices);

    labels[device][0] = 0;

    for(int i=0; i < count; i++)
    {
        if(devices[i].id != device)
            continue;

        snprintf(labels[device], sizeof(labels[device]), "%s", devices[i].volumeLabel);

        int c = strlen(labels[device]) - 1;

        while(c >= 0 && labels[device][c] == ' ')
            labels[device][c--] = 0;
    }
    return labels[device];
}

void GetFullPath(BROWSERENTRY *entry, char *path)
{
    if(!entry)
    {
        path[0] = 0;
        return;
    }

    int device;

    if(FindDevice(entry->file, &device))
        sprintf(path, "%s", entry->file);
    else
        sprintf(path, "%s%s", browser.dir, entry->file);
}

/****************************************************************************
 * FindDevice
 ***************************************************************************/
bool FindDevice(char * filepath, int * device)
{
    if(!filepath || filepath[0] == 0)
        return false;

    int count = 0;
    const int * candidates = platform->getFileSystem()->getValidLoadDevices(count);

    for(int i = 0; i < count; i++)
    {
        if(candidates[i] == DEVICE_AUTO)
            continue;

        const char * prefix = platform->getFileSystem()->getDevicePrefix(candidates[i]);
        size_t len = prefix ? strlen(prefix) : 0; // eg. "sd:/" -> compare against "sd:"
        if(len > 1 && strncmp(filepath, prefix, len - 1) == 0)
        {
            *device = candidates[i];
            return true;
        }
    }

    // WiiMC's own: Internet streams, and numbered SMB and FTP sites
    if(IsAllowedProtocol(filepath))
    {
        *device = DEVICE_INTERNET;
        return true;
    }

    if(ShareNumber(filepath) > 0)
    {
        if(strncmp(filepath, "smb", 3) == 0)
        {
            *device = DEVICE_SMB;
            return true;
        }
        if(strncmp(filepath, "ftp", 3) == 0)
        {
            *device = DEVICE_FTP;
            return true;
        }
    }
    return false;
}

// 1 to 9 for smb1: and ftp1: style paths, else -1
int ShareNumber(const char * path)
{
    if(strlen(path) < 4)
        return -1;

    int num = atoi(&path[3]);
    return (num > 0 && num < 10) ? num : -1;
}

// settings, playlists and resume points saved by earlier versions say sd1:
// and usb1:
void UpdateDeviceName(char * path)
{
    if(strncmp(path, "sd1:", 4) == 0)
        memmove(path + 2, path + 3, strlen(path + 3) + 1);
    else if(strncmp(path, "usb1:", 5) == 0)
        memmove(path + 3, path + 4, strlen(path + 4) + 1);
}

/****************************************************************************
 * ChangeInterface
 * Attempts to mount/configure the device specified. Owns the retry/prompt
 * policy; the platform driver just reports a single mount attempt's result.
 ***************************************************************************/
bool ChangeInterface(int device, bool silent)
{
    if(device == DEVICE_AUTO)
        return false;

    if(device == DEVICE_INTERNET)
        return InitializeNetwork(silent);

    if(device == DEVICE_DVD)
    {
        const char *error = NULL;

        if(__di_check_ahbprot() != 1)
            error = "WiiMC does not have DVD access.";
        else if(!DI_CheckDVDSupport())
            error = "DVD playback is not supported on this Wii.";

        if(error)
        {
            if(!silent)
                ErrorPrompt(error);
            return false;
        }

        if(!silent)
            ShowAction("Loading DVD...");
    }

    int retry = 1;
    MountResult result = MountResult::DeviceNotFound;

    while(retry)
    {
        RunWithGuiUpdates([&]() { result = platform->getFileSystem()->mountStorageDevice(device); });

        if(result == MountResult::Success || silent)
            break;

        retry = ErrorPromptRetry(platform->getFileSystem()->mountResultMessage(device, result));
    }

    if(device == DEVICE_DVD)
    {
        if(!silent)
            CancelAction();

        if(result == MountResult::Success)
            dvdLastUsed = gettime();
    }

    return result == MountResult::Success;
}

bool ChangeInterface(char * filepath, bool silent)
{
    int device = -1;

    if(!filepath || !FindDevice(filepath, &device))
        return false;

    // SMB and FTP sites are WiiMC's, as it has several of each
    if(device == DEVICE_SMB)
        return ConnectShare(ShareNumber(filepath), silent);
    if(device == DEVICE_FTP)
        return ConnectFTP(ShareNumber(filepath), silent);

    return ChangeInterface(device, silent);
}

void FindAppPath()
{
    static const int devices[] = { DEVICE_SD, DEVICE_USB, DEVICE_USB2, DEVICE_USB3 };
    char filepath[MAXPATHLEN];
    u64 start = gettime();

    for(int i=0; i < 4; i++)
    {
        // The Homebrew Channel reloads IOS before it starts an app, which
        // resets the USB bus, and some drives take seconds to answer
        while(devices[i] == DEVICE_USB && !ChangeInterface(DEVICE_USB, SILENT) &&
            diff_sec(start, gettime()) < 5)
            usleep(250000); // 1/4 sec

        if(!ChangeInterface(devices[i], SILENT))
            continue;

        sprintf(filepath, "%sapps/%s", platform->getFileSystem()->getMountPath(devices[i]), APPFOLDER);

        DIR *dir = opendir(filepath);

        if(dir)
        {
            closedir(dir);
            strcpy(appPath, filepath);
            return;
        }
    }
}

/****************************************************************************
 * FileSortCallback
 *
 * Quick sort callback to sort file entries with the following order:
 *   .
 *   ..
 *   <dirs>
 *   <files>
 ***************************************************************************/
static int FileSortCallback(const void *f1, const void *f2)
{
    if(!((BROWSERENTRY *)f1)->file || !((BROWSERENTRY *)f2)->file)
        return -1;

    // Special case for implicit directories
    if(((BROWSERENTRY *)f1)->file[0] == '.' || ((BROWSERENTRY *)f2)->file[0] == '.')
    {
        if(strcmp(((BROWSERENTRY *)f1)->file, ".") == 0) { return -1; }
        if(strcmp(((BROWSERENTRY *)f2)->file, ".") == 0) { return 1; }
        if(strcmp(((BROWSERENTRY *)f1)->file, "..") == 0) { return -1; }
        if(strcmp(((BROWSERENTRY *)f2)->file, "..") == 0) { return 1; }
    }

    // If one is a file and one is a directory the directory is first. The
    // YouTube screen counts as a directory.
    bool d1 = ((BROWSERENTRY *)f1)->type == TYPE_FOLDER || ((BROWSERENTRY *)f1)->type == TYPE_YOUTUBE;
    bool d2 = ((BROWSERENTRY *)f2)->type == TYPE_FOLDER || ((BROWSERENTRY *)f2)->type == TYPE_YOUTUBE;
    if(d1 && !d2) return -1;
    if(!d1 && d2) return 1;

    return strcasecmp(((BROWSERENTRY *)f1)->file, ((BROWSERENTRY *)f2)->file);
}

/****************************************************************************
 * StripExt
 *
 * Strips an extension from a filename
 ***************************************************************************/
void StripExt(char* string)
{
    char* loc_dot;

    if(string == NULL || strlen(string) < 4)
        return;

    loc_dot = strrchr(string,'.');
    if (loc_dot != NULL)
        *loc_dot = 0; // strip file extension
}

void GetExt(char *file, char *ext)
{
    ext[0] = 0;

    if(!file || file[strlen(file)-1] == '/')
        return;

    char *file_ext = strrchr(file,'.');

    if(file_ext == NULL)
        return;

    file_ext++;
    int i = 0;

    while(i < 6 && file_ext[i] != 0)
    {
        if(!isalnum(file_ext[i]))
        {
            ext[0] = 0;
            return;
        }

        ext[i] = file_ext[i];
        i++;
    }

    // extension is too long
    if(i == 6 && file_ext[i] != 0)
    {
        ext[0] = 0;
        return;
    }

    ext[i] = 0;

    // check if this extension contains valid characters
    for(int n=0; n < i; n++)
    {
        if(!isalnum(ext[n]))
        {
            ext[0] = 0;
            break;
        }
    }
}

bool IsPlaylistExt(char *ext)
{
    if(!ext || ext[0] == 0)
        return false;

    int j=0;
    do
    {
        if (strcasecmp(ext, validPlaylistExtensions[j]) == 0)
            return true;
    } while (validPlaylistExtensions[++j][0] != 0);

    return false;
}

bool IsVideoExt(char *ext)
{
    if(!ext || ext[0] == 0)
        return false;

    int j=0;
    do
    {
        if (strcasecmp(ext, validVideoExtensions[j]) == 0)
            return true;
    } while (validVideoExtensions[++j][0] != 0);

    return false;
}

bool IsAudioExt(char *ext)
{
    if(!ext || ext[0] == 0)
        return false;

    int j=0;
    do
    {
        if (strcasecmp(ext, validAudioExtensions[j]) == 0)
            return true;
    } while (validAudioExtensions[++j][0] != 0);

    return false;
}

bool IsImageExt(char *ext)
{
    if(!ext || ext[0] == 0)
        return false;

    int j=0;
    do
    {
        if (strcasecmp(ext, validImageExtensions[j]) == 0)
            return true;
    } while (validImageExtensions[++j][0] != 0);

    return false;
}

static bool IsSubtitleExt(char *ext)
{
    if(!ext || ext[0] == 0)
        return false;

    int j=0;
    do
    {
        if (strcasecmp(ext, validSubtitleExtensions[j]) == 0)
            return true;
    } while (validSubtitleExtensions[++j][0] != 0);

    return false;
}

// check that this file's extension is on the list of visible file types
bool IsAllowedExt(char *ext)
{
    if(!ext || ext[0] == 0)
        return false;

    if(menuCurrent == MENU_BROWSE_VIDEOS || menuCurrent == MENU_BROWSE_ONLINEMEDIA)
        if(IsVideoExt(ext)) return true;
    if(menuCurrent == MENU_BROWSE_MUSIC || menuCurrent == MENU_BROWSE_ONLINEMEDIA)
        if(IsAudioExt(ext)) return true;
    // the formats the viewer reads
    if(menuCurrent == MENU_BROWSE_PICTURES)
        if(strcasecmp(ext, "jpg") == 0 || strcasecmp(ext, "jpeg") == 0 || strcasecmp(ext, "png") == 0)
            return true;

    return false;
}

bool IsAllowedProtocol(char *file)
{
    if(!file)
        return false;

    char *pos = strchr(file,':');
    if(pos == NULL || pos-file > 5 || pos[1] != '/' || pos[2] != '/')
        return false;

    char protocol[6];
    strncpy(protocol,file,pos-file);
    protocol[(pos-file)]='\0';

    int j=0;
    do
    {
        if (strcasecmp(protocol, validInternetProtocols[j]) == 0)
            return true;
    } while (validInternetProtocols[++j][0] != 0);

    return false;
}

// http:// or https://
bool IsHttpUrl(const char *file)
{
    return strncmp(file, "http:", 5) == 0 || strncmp(file, "https:", 6) == 0;
}

bool IsInternetStream(char *file)
{
    int start;

    if(strncmp(file, "http://", 7) == 0)
        start = 7;
    else if(strncmp(file, "https://", 8) == 0)
        start = 8;
    else
        return false;

    char *pos = strchr(&file[start], '/');

    if(!pos || pos == &file[strlen(file)-1])
        return true;

    return false;
}

// page the listing so that entry index is on it
static void ShowPageOf(int index)
{
    int pagesize = 11;

    if(menuCurrent == MENU_BROWSE_MUSIC || (menuCurrent == MENU_BROWSE_ONLINEMEDIA && wiiAudioOnly()))
        pagesize = 8;

    int newIndex = 0;

    if(index >= pagesize)
    {
        newIndex = (index / pagesize) * pagesize;

        if(newIndex + pagesize > browser.numEntries)
            newIndex = browser.numEntries - pagesize;

        if(newIndex < 0)
            newIndex = 0;
    }
    browser.pageIndex = newIndex;
}

void FindDirectory()
{
    // move to the last directory
    for(int i=1; i < browser.numEntries; i++)
    {
        if(browserList[i].file && strcmp(browserList[i].file, browser.lastdir) == 0)
        {
            ShowPageOf(i);
            browser.selIndex = i;
            findLoadedFile = 2;
            break;
        }
    }
    browser.lastdir[0] = 0; // only try to select the directory once
}

void FindFile()
{
    // browser.dir[0] == 0 is causing a glitch preventing the selector to update correctly,
    // only affects online media section. So, I'm adding an exception here.
    if(loadedFile[0] == 0 || (browser.dir[0] == 0 && menuCurrent != MENU_BROWSE_ONLINEMEDIA) || (menuCurrent != MENU_BROWSE_VIDEOS && menuCurrent != MENU_BROWSE_MUSIC && menuCurrent != MENU_BROWSE_ONLINEMEDIA))
    {
        findLoadedFile = 0;
        return;
    }

    int indexFound = -1;
    char file[MAXPATHLEN];

    for(int i=0; i < browser.numEntries; i++)
    {
        GetFullPath(&browserList[i], file);
        if(strcmp(file, loadedFile) == 0)
        {
            indexFound = i;
            break;
        }
    }

    // move to this file
    if(indexFound > 0)
    {
        if(wiiIsPlaying())
            browserList[indexFound].icon = ICON_PLAY;
        foundArt = true;

        if(!selectLoadedFile) // only move to the file when first returning from the video
            return;

        ShowPageOf(indexFound); // page 0 fixes music going back
        browser.selIndex = indexFound;
        findLoadedFile = 2;
    }
    selectLoadedFile = false; // only try to select loaded file once
}

bool ParseDone()
{
    MutexLock guard(ParseLock());
    return !parseBackground;
}

int ParseJPEG()
{
    // Count how many JPEG files are found in the banner folder
    u32 count = 0;
    DIR *dir;
    struct dirent *entry = NULL;
    dir = opendir(WiiSettings.bannerFolder);
    if (dir != NULL) {
        while ((entry = readdir(dir)))
        {
            size_t length = strlen(entry->d_name);
            if (length > 4 && (strcasecmp(entry->d_name+length-4, ".JPG") == 0 ||
                                strcasecmp(entry->d_name+length-5, ".JPEG") == 0 ||
                                strcasecmp(entry->d_name+length-4, ".PNG") == 0))
            {
                count++;
                if(count > 9000)
                    break;
            }
        }
    }
    return count;
}

/****************************************************************************
 * SortBrowserList
 *
 * Sorts the first count entries of browserList and makes them the listing.
 * The selection stays on its entry wherever that moves to.
 ***************************************************************************/
static void SortBrowserList(int count)
{
    char *selected = browser.selIndex < browser.numEntries ? browserList[browser.selIndex].file : NULL;

    qsort(browserList, count, sizeof(BROWSERENTRY), FileSortCallback);

    for(int i=0; selected && i < count; i++)
    {
        if(browserList[i].file == selected)
        {
            browser.selIndex = i;
            break;
        }
    }
    browser.numEntries = count;
}

// The caller holds ParseLock(). *overflow is set if the list ran out of room -
// the caller tells the user once the lock is released
static bool ParseDirEntries(int batchSize, bool * overflow)
{
    if(!dirHandle)
    {
        parseBackground = false;
        return false;
    }

    char ext[7];
    char path[MAXPATHLEN];
    struct dirent *entry = NULL;
    bool listFull = false;
    int added = 0;

    while(added < batchSize && !parseHalt)
    {
        entry = readdir(dirHandle);

        if(entry == NULL)
            break;

        if(entry->d_name[0] == '.' || entry->d_name[0] == '$')
            continue;

        bool isdir = (entry->d_type == DT_DIR);

        // skip this file if it's not an allowed extension
        if(!isdir)
        {
            GetExt(entry->d_name, ext);

            if(menuCurrent == MENU_BROWSE_VIDEOS && IsSubtitleExt(ext))
            {
                LISTENTRY *s_entry = AddEntrySubs();
                if(s_entry)
                    s_entry->file = mem2_strdup(entry->d_name, MEM2_BROWSER);
                if(!s_entry || !s_entry->file) // no mem
                {
                    DeleteEntrySubs(s_entry);
                    listFull = true;
                    break;
                }
            }

            if(!IsAllowedExt(ext) && (!IsPlaylistExt(ext) || menuCurrent == MENU_BROWSE_PICTURES))
                continue;
        }

        // not counted in numEntries until it has been sorted into place
        BROWSERENTRY *f_entry = NewBrowserEntry(browser.numEntries + added);

        if(!f_entry)
        {
            listFull = true;
            break;
        }

        f_entry->file = mem2_strdup(entry->d_name, MEM2_BROWSER);

        if(!f_entry->file || (isdir && !(f_entry->display = mem2_strdup(entry->d_name, MEM2_BROWSER)))) // no mem
        {
            FreeBrowserEntry(f_entry);
            listFull = true;
            break;
        }

        /* Video mode thumbnails */
        if(WiiSettings.artwork && (menuCurrent == MENU_BROWSE_VIDEOS || menuCurrent == MENU_BROWSE_MUSIC))
        {
            GetFullPath(f_entry, path);
            /* Remove the extension. */
            //NOTE: A folder will be assumed to have an extension if a period is detected.
            //An exception could be made, but more stuff in menu.cpp would need to be changed
            //so for now it's best to adjust folder names to avoid this issue.
            StripExt(path);
            strlcat(path, ".jpg", sizeof(path));

            f_entry->xml = mem2_strdup(path, MEM2_BROWSER);
            f_entry->image = mem2_strdup(path, MEM2_BROWSER);
        }

        if(isdir)
        {
            f_entry->type = TYPE_FOLDER;
            f_entry->icon = ICON_FOLDER;
        }
        else
        {
            if(IsPlaylistExt(ext))
                f_entry->type = TYPE_PLAYLIST;

            f_entry->icon = ICON_NONE;

            if(menuCurrent == MENU_BROWSE_VIDEOS)
            {
                // check if this file was watched
                GetFullPath(f_entry, path);
                char *partitionlabel = GetPartitionLabel(path);
                if(wiiFindRestorePoint(path, partitionlabel))
                    f_entry->icon = ICON_CHECK;
            }
            else if(menuCurrent == MENU_BROWSE_MUSIC)
            {
                // check if this file is in the playlist
                if(MusicPlaylistFind(f_entry))
                    f_entry->icon = ICON_FILE_CHECKED;
                else
                    f_entry->icon = ICON_FILE;
            }
        }
        added++;
    }

    if(added > 0)
        SortBrowserList(browser.numEntries + added);

    if(listFull)
        *overflow = true;

    if(entry == NULL || parseHalt || listFull)
    {
        if(!parseHalt)
        {
            if(browser.lastdir[0] != 0)
                FindDirectory(); // try to find and select the last directory

            if(findLoadedFile == 1)
                FindFile(); // try to find and select the last loaded file

            UpdateBrowser();
        }

        closedir(dirHandle); // close directory
        dirHandle = NULL;
        parseBackground = false;
        return false; // no more entries
    }
    UpdateBrowser();
    return true; // more entries
}

static void WarnListFull()
{
    InfoPrompt("Warning", "This directory contains more entries than the maximum allowed. Not all entries will be visible.");
}

/****************************************************************************
 * ContinueParseTask
 *
 * Queued on the worker thread, indexing a directory PARSE_BATCH_SIZE
 * entries at a time
 ***************************************************************************/
static void ContinueParseTask(void *)
{
    bool more;
    bool overflow = false;
    {
        MutexLock guard(ParseLock());
        more = ParseDirEntries(PARSE_BATCH_SIZE, &overflow);
    }

    if(overflow)
        WarnListFull(); // from this thread, shown by the menu later

    if(more)
    {
        usleep(THREAD_SLEEP); // let the menu run between batches
        QueueBackgroundTask(ContinueParseTask, NULL);
    }
}

/***************************************************************************
 * ParseDirectory
 *
 * Browse subdirectories
 **************************************************************************/
int
ParseDirectory()
{
    char msg[1024];
    int retry = 1;

    {
        // The worker may be part-way through an earlier scan. From here on it
        // finds no directory to read, and the browser is ours alone to reset
        MutexLock guard(ParseLock());

        parseBackground = false;

        if(dirHandle)
        {
            closedir(dirHandle);
            dirHandle = NULL;
        }

        ResetFiles(); // reset browser
    }

    DIR *d = NULL;

    // open the directory - this and asking the user can wait on the GUI, so no lock is held
    while(d == NULL && retry == 1)
    {
        RunWithGuiUpdates([&]() { d = opendir(browser.dir); });

        if(d == NULL)
        {
            snprintf(msg, sizeof(msg), "%s %s", gettext("Error opening"), browser.dir);
            retry = ErrorPromptRetry(msg);

            if(retry)
            {
                int device = -1;
                FindDevice(browser.dir, &device);

                if(device == DEVICE_SMB)
                    ReconnectShare(ShareNumber(browser.dir), NOTSILENT);
                else if(device > DEVICE_AUTO && device < DEVICE_LENGTH)
                {
                    // mount it again from scratch
                    platform->getFileSystem()->invalidateStorageDevice(device);
                    ChangeInterface(device, NOTSILENT);
                }
            }
        }
    }

    // if we can't open the dir, try higher levels
    if (d == NULL)
    {
        RunWithGuiUpdates([&]()
        {
            char * devEnd = strrchr(browser.dir, '/');

            while(!IsDeviceRoot(browser.dir))
            {
                devEnd[0] = 0; // strip slash
                devEnd = strrchr(browser.dir, '/');

                if(devEnd == NULL)
                    break;

                devEnd[1] = 0; // strip remaining file listing
                d = opendir(browser.dir);
                if (d)
                    break;
            }
        });
    }

    if(d == NULL)
        return -1;

    bool overflow = false;

    RunWithGuiUpdates([&]()
    {
        MutexLock guard(ParseLock());

        // add Up One Level
        BROWSERENTRY *f_entry = AddEntryFiles();

        if(f_entry)
        {
            f_entry->file = mem2_strdup("..", MEM2_BROWSER);
            f_entry->display = mem2_strdup(gettext(" .."), MEM2_BROWSER);
        }

        if(!f_entry || !f_entry->file || !f_entry->display) // no mem
        {
            DeleteEntryFiles(f_entry);
            closedir(d);
            return;
        }

        f_entry->type = TYPE_FOLDER; // flag this as a dir
        f_entry->icon = ICON_FOLDER;

        dirHandle = d;
        parseHalt = false;
        findLoadedFile = 1;

        // show the first small batch right away, then finish in the background
        if(ParseDirEntries(PARSE_FIRST_BATCH, &overflow))
            parseBackground = QueueBackgroundTask(ContinueParseTask, NULL); // can't start until this task returns
    });

    if(overflow)
        WarnListFull();

    return browser.numEntries;
}

typedef struct
{
    int type; // 0 - unsupported, 1 - video, 2 - playlist, 3 - search
    char name[MAXJOLIET + 1];
    char url[MAXPATHLEN + 1];
    char thumb[MAXJOLIET + 1];
    char xml[MAXJOLIET + 1];
    char tunein[MAXJOLIET + 1];
    char processor[MAXPATHLEN + 1];
} PLXENTRY;

#define MAX_PLX_SIZE (512*1024)

int find_iss = 0;

static int ParsePLXPlaylist()
{
    char *buffer = (char*)mem2_malloc(MAX_PLX_SIZE, MEM2_OTHER);

    if(!buffer)
        return 0;

    memset(buffer, 0, MAX_PLX_SIZE);
    int size = 0;

    if(IsHttpUrl(browser.dir))
        size = http_request(browser.dir, NULL, buffer, MAX_PLX_SIZE, SILENT);
    else
        size = LoadFile(buffer, MAX_PLX_SIZE, browser.dir, SILENT);

    if(size == 0)
    {
        mem2_free(buffer, MEM2_OTHER);
        if(browser.numEntries > 0 && browserList[browser.selIndex].type == TYPE_SEARCH)
            return -4;
        return 0;
    }

    // attempt to parse buffer
    bool plxFile = false;
    int numEntries = 0;
    int c, lineptr = 0;
    char line[4096];

    PLXENTRY *list = (PLXENTRY *)malloc(sizeof(PLXENTRY));
    char attribute[1024], value[1024];
    PLXENTRY newEntry;
    memset(&newEntry, 0, sizeof(PLXENTRY));

    while(lineptr < size)
    {
        // setup next line
        line[0] = 0;
        c = 0;
        while(c < 4096 && lineptr+c < size)
        {
            if(buffer[lineptr+c] == '\n')
            {
                snprintf(line, c+1, "%s", &buffer[lineptr]);
                if(line[c-1] == '\r') line[c-1] = 0;
                break;
            }
            c++;
        }
        // line too long or we've run out of new lines
        if(c == 4096 || lineptr+c > size)
            break; // discard anything remaining

        lineptr += c+1;

        if(c <= 2)
            continue;

        if(sscanf(line, "%[^=]=%[^\n]", attribute, value) == 2)
        {
            if(strncmp(attribute, "version", 7) == 0)
            {
                plxFile = true;
            }
            else if(strncmp(attribute, "type", 4) == 0)
            {
                // we're on a new entry - add previous entry to list, if complete
                if(newEntry.type > 0 && strlen(newEntry.name) > 0 &&
                    strlen(newEntry.url) > 0 && newEntry.processor[0] == 0 &&
                    IsAllowedProtocol(newEntry.url))
                {
                    memcpy(&list[numEntries], &newEntry, sizeof(PLXENTRY));
                    numEntries++;
                    PLXENTRY * newList = (PLXENTRY *)realloc(list, (numEntries+1) * sizeof(PLXENTRY));
                    if(!newList) // failed to allocate required memory
                    {
                        free(list);
                        mem2_free(buffer, MEM2_OTHER);
                        return -1; // too many files
                    }
                    else
                    {
                        list = newList;
                    }
                }

                // blank values
                memset(&newEntry, 0, sizeof(PLXENTRY));

                if(strncmp(value, "video", 5) == 0 || strncmp(value, "audio", 5) == 0)
                    newEntry.type = 1;
                else if(strncmp(value, "playlist", 8) == 0)
                    newEntry.type = 2;
                else if(strncmp(value, "search", 6) == 0)
                    newEntry.type = 3;
            }
            else if(strncmp(attribute, "name", 4) == 0)
            {
                snprintf(newEntry.name, MAXJOLIET, "%s", value);
            }
            else if(strncmp(attribute, "URL", 3) == 0)
            {
                snprintf(newEntry.url, MAXPATHLEN, "%s", value);
            }
            else if(strncmp(attribute, "thumb", 5) == 0)
            {
                snprintf(newEntry.thumb, MAXJOLIET, "%s", value);
            }
            else if(strncmp(attribute, "xml", 3) == 0)
            {
                snprintf(newEntry.xml, MAXJOLIET, "%s", value);
            }
            else if(strncmp(attribute, "tunein", 3) == 0)
            {
                snprintf(newEntry.tunein, MAXJOLIET, "%s", value);
            }
            else if(strncmp(attribute, "processor", 9) == 0)
            {
                snprintf(newEntry.processor, MAXPATHLEN, "%s", value);
            }
        }
    }

    // add the final entry
    if(newEntry.type > 0 && strlen(newEntry.name) > 0 &&
        strlen(newEntry.url) > 0 && newEntry.processor[0] == 0 &&
        IsAllowedProtocol(newEntry.url))
    {
        memcpy(&list[numEntries], &newEntry, sizeof(PLXENTRY));
        numEntries++;
    }

    if(numEntries == 0)
    {
        free(list);
        mem2_free(buffer, MEM2_OTHER);

        if(plxFile && browserList[browser.selIndex].type == TYPE_SEARCH)
            return -5;
        else
            return -2;
    }

    char *root = (char*)BrowserHistoryRetrieve();
    char ext[7];
    GetExt(root, ext);

    ResetFiles();

    BROWSERENTRY *f_entry = AddEntryFiles();

    if(!f_entry)
    {
        free(list);
        mem2_free(buffer, MEM2_OTHER);
        return -1;
    }

    f_entry->file = mem2_strdup(BrowserHistoryRetrieve(), MEM2_BROWSER);
    if(!f_entry->file) // no mem
    {
        DeleteEntryFiles(f_entry);
        free(list);
        mem2_free(buffer, MEM2_OTHER);
        return -1;
    }
    f_entry->display = mem2_strdup(gettext(" .."), MEM2_BROWSER);
    if(!f_entry->display) // no mem
    {
        DeleteEntryFiles(f_entry);
        free(list);
        mem2_free(buffer, MEM2_OTHER);
        return -1;
    }
    f_entry->icon = ICON_FOLDER;

    if(IsPlaylistExt(ext) || IsHttpUrl(root))
        f_entry->type = TYPE_PLAYLIST;
    else
        f_entry->type = TYPE_FOLDER;

    for(int i=0; i < numEntries; i++)
    {
        f_entry = AddEntryFiles();
        if(!f_entry) // add failed
        {
            free(list);
            mem2_free(buffer, MEM2_OTHER);
            return -1;
        }

        if(list[i].url[0])
        {
            f_entry->file = mem2_strdup(list[i].url, MEM2_BROWSER);
            if(!f_entry->file) // no mem
            {
                DeleteEntryFiles(f_entry);
                free(list);
                mem2_free(buffer, MEM2_OTHER);
                return -1;
            }
        }

        if(list[i].name[0])
        {
            f_entry->display = mem2_strdup(list[i].name, MEM2_BROWSER);
            if(!f_entry->display) // no mem
            {
                DeleteEntryFiles(f_entry);
                free(list);
                mem2_free(buffer, MEM2_OTHER);
                return -1;
            }
        }

        if(list[i].thumb[0])
        {
            f_entry->image = mem2_strdup(list[i].thumb, MEM2_BROWSER);
            if(!f_entry->image) // no mem
            {
                DeleteEntryFiles(f_entry);
                free(list);
                mem2_free(buffer, MEM2_OTHER);
                return -1;
            }
        }

        if(list[i].xml[0])
        {
            f_entry->xml = mem2_strdup(list[i].xml, MEM2_BROWSER);
            if(!f_entry->xml) // no mem
            {
                DeleteEntryFiles(f_entry);
                free(list);
                mem2_free(buffer, MEM2_OTHER);
                return -1;
            }
        }

        if(list[i].tunein[0])
        {
            f_entry->tunein = mem2_strdup(list[i].tunein, MEM2_BROWSER);
            if(!f_entry->tunein) // no mem
            {
                DeleteEntryFiles(f_entry);
                free(list);
                mem2_free(buffer, MEM2_OTHER);
                return -1;
            }
        }

        if(list[i].type == 2)
            f_entry->type = TYPE_PLAYLIST;
        else if(list[i].type == 3)
            f_entry->type = TYPE_SEARCH;

    }
    free(list);
    mem2_free(buffer, MEM2_OTHER);

    // try to find and select the last loaded file
    FindFile();
    UpdateBrowser();
    return browser.numEntries;
}

/****************************************************************************
 * ParsePlaylistFile
 *
 * Loads a playlist selected from the filebrowser into the filebrowser
 ***************************************************************************/
int ParsePlaylistFile()
{
    int res;
    char ext[7];
    GetExt(browser.dir, ext);

    // if this file has no extension, try parsing it as a plx anyway
    if(ext[0] == 0 || strcmp(ext, "plx") == 0)
    {
        RunWithGuiUpdates([&]() { res = ParsePLXPlaylist(); });

        switch(res)
        {
            case 0:
            case -4:
                if(ext[0] != 0)
                    ErrorPrompt("Error loading playlist!");
                break;
            case -1:
                ErrorPrompt("Out of memory: too many files!");
                break;
            case -2:
                if(ext[0] != 0)
                    ErrorPrompt("Playlist does not contain any supported entries!");
                break;
            case -3: // blank search query
            case -5: // search query - no results
                break;
        }

        // we parsed the list, or we failed and it was a .plx
        if(res > 0 || res <= -3 || ext[0] != 0)
            return res;
    }

    // allow MPlayer to try parsing the file
    play_tree_t * list = NULL;

    RunWithGuiUpdates([&]() { list = parse_playlist_file(browser.dir); });

    if(!list)
    {
        if(ext[0] != 0 && IsPlaylistExt(ext))
            ErrorPrompt("Error loading playlist!");
        return 0;
    }

    // MPlayer thinks it can parse anything. We should check if this list is sane
    play_tree_iter_t *pt_iter = pt_iter_create(&list, NULL);

    if(!pt_iter)
    {
        play_tree_free(list, 1);
        ErrorPrompt("Error loading playlist!");
        return 0;
    }

    bool browserReset = false;
    char *start;
    char file[MAXPATHLEN];
    play_tree_t* i;
    BROWSERENTRY *f_entry;

    for(i = pt_iter->tree; i != NULL; i = i->next)
    {
        if(!i->files || strlen(i->files[0]) >= MAXPATHLEN)
            continue;

        int device;

        if(!FindDevice(i->files[0], &device))
            continue;

        GetExt(i->files[0], ext);

        if(!IsAllowedProtocol(i->files[0]) && !IsAllowedExt(ext) && !IsPlaylistExt(ext))
            continue;

        strcpy(file, i->files[0]);
        CleanupPath(file);

        if(file[0] == 0)
            continue;

        if(!browserReset)
        {
            browserReset = true;

            ResetFiles();
            f_entry = AddEntryFiles();

            if(!f_entry) // add failed
                break;

            char *root = (char*)BrowserHistoryRetrieve();

            if(root[0] != 0)
            {
                GetExt(root, ext);
                f_entry->file = mem2_strdup(root, MEM2_BROWSER);
                if(!f_entry->file) //no mem
                {
                    DeleteEntryFiles(f_entry);
                    break;
                }

                if(IsPlaylistExt(ext) || IsHttpUrl(root))
                    f_entry->type = TYPE_PLAYLIST;
                else
                    f_entry->type = TYPE_FOLDER;
            }
            else if(!IsAllowedProtocol(file))
            {
                f_entry->file = mem2_strdup("..", MEM2_BROWSER);
                if(!f_entry->file) // no mem
                {
                    DeleteEntryFiles(f_entry);
                    break;
                }
                f_entry->type = TYPE_FOLDER;
            }

            f_entry->display = mem2_strdup(gettext(" .."), MEM2_BROWSER);
            if(!f_entry->display) // no mem
            {
                DeleteEntryFiles(f_entry);
                break;
            }
            f_entry->icon = ICON_FOLDER;

        }

        f_entry = AddEntryFiles();
        if(!f_entry) // add failed
        {
nomemParsePlaylistFile:
            InfoPrompt("Warning", "This playlist contains more entries than the maximum allowed. Not all entries will be visible.");
            break;
        }

        f_entry->file = mem2_strdup(file, MEM2_BROWSER);
        if(!f_entry->file) // no mem
        {
            DeleteEntryFiles(f_entry);
            goto nomemParsePlaylistFile;
        }

        // use parameter pt_prettyformat_title for displayname if it exists
        if(i->params)
        {
            for (int n = 0; i->params[n].name != NULL; n++)
            {
                if(strcasecmp(i->params[n].name,PLAY_TREE_PARAM_PRETTYFORMAT_TITLE) != 0)
                    continue;
                if(i->params[n].value == NULL)
                    break;
                f_entry->display = mem2_strdup(i->params[n].value, MEM2_BROWSER);
                if(!f_entry->display) // no mem
                {
                    DeleteEntryFiles(f_entry);
                    goto nomemParsePlaylistFile;
                }
                /* M3U thumbnails */
                //printf("thumb title: %s", i->params[n].image);
                f_entry->image = mem2_strdup(i->params[n].image, MEM2_BROWSER);
            //  f_entry->xml = mem2_strdup("sd1:/apps/wiimc/The Road to El Dorado.xml", MEM2_BROWSER);
                break;
            }
        }

        if(!f_entry->display)
        {
            start = strrchr(i->files[0],'/');

            // use part after last / for display name, if it's not already the end of the string
            if(start != NULL && start[1] != 0)
            {
                start++;
                f_entry->display = mem2_strdup(start, MEM2_BROWSER);
            }
            else
            {
                f_entry->display = mem2_strdup(i->files[0], MEM2_BROWSER);
            }
            if(!f_entry->display) // no mem
            {
                DeleteEntryFiles(f_entry);
                goto nomemParsePlaylistFile;
            }

            // hide the file's extension
            if(WiiSettings.hideExtensions)
                StripExt(f_entry->display);
        }

        if(IsPlaylistExt(ext))
            f_entry->type = TYPE_PLAYLIST;

        if(menuCurrent == MENU_BROWSE_MUSIC)
        {
            // check if this file is in the playlist
            if(MusicPlaylistFind(f_entry))
                f_entry->icon = ICON_FILE_CHECKED;
            else
                f_entry->icon = ICON_FILE;
        }

    }

    pt_iter_destroy(&pt_iter);
    play_tree_free(list, 1);

    if(!browserReset)
    {
        ErrorPrompt("Playlist does not contain any supported entries!");
        return 0;
    }

    // try to find and select the last loaded file
    FindFile();
    UpdateBrowser();

    return browser.numEntries;
}

/****************************************************************************
 * ParseOnlineMedia
 *
 * Loads the current online media list into the filebrowser
 ***************************************************************************/
int ParseOnlineMedia()
{
    if(browserOnlineMedia.first == NULL)
        return 0;

    BROWSERENTRY *f_entry;
    LISTENTRY *om_entry;

    if(browser.dir[0] != 0)
    {
        f_entry = AddEntryFiles();

        if(!f_entry)
            return 0;

        f_entry->file = mem2_strdup("..", MEM2_BROWSER);
        if(!f_entry->file) // no mem
        {
            DeleteEntryFiles(f_entry);
            return 0;
        }
        f_entry->display = mem2_strdup(gettext(" .."), MEM2_BROWSER);
        if(!f_entry->display) // no mem
        {
            DeleteEntryFiles(f_entry);
            return 0;
        }
        f_entry->type = TYPE_FOLDER;
        f_entry->icon = ICON_FOLDER;
    }

    char tmpurl[MAXPATHLEN];
    char tmpurl2[MAXPATHLEN*3];
    int dirLen = strlen(browser.dir);

    om_entry = browserOnlineMedia.first;
    while(om_entry)
    {
        if(!om_entry->file || !om_entry->url)
        {
            om_entry = om_entry->next;
            continue;
        }

        int filepathLen = strlen(om_entry->file);

        // add file
        if(strcmp(browser.dir, om_entry->file) == 0)
        {
            // unknown protocol - reject entry
            if(!IsAllowedProtocol(om_entry->url) && strstr(om_entry->url, "://") != NULL)
            {
                om_entry = om_entry->next;
                continue;
            }

            f_entry = AddEntryFiles();

            if(!f_entry)
                break;

            if(IsAllowedProtocol(om_entry->url))
                snprintf(tmpurl, MAXPATHLEN, "%s", om_entry->url);
            else // protocol not specified - assume http:// and append
                snprintf(tmpurl, MAXPATHLEN, "http://%s", om_entry->url);

            url_unescape_string(tmpurl2, tmpurl);
            f_entry->file = mem2_strdup(tmpurl2, MEM2_BROWSER);
            if(f_entry->file == NULL) //no mem
            {
                DeleteEntryFiles(f_entry);
                break;
            }
            if(om_entry->display)
            {
            f_entry->display = mem2_strdup(om_entry->display, MEM2_BROWSER);
                if(f_entry->display == NULL) //no mem
                {
                    DeleteEntryFiles(f_entry);
                    break;
                }
            }
            if(om_entry->image)
            {
            f_entry->image = mem2_strdup(om_entry->image, MEM2_BROWSER);
                if(f_entry->image == NULL) //no mem
                {
                    DeleteEntryFiles(f_entry);
                    break;
                }
            }
            // For dynamic artwork from tunein
            if(om_entry->tunein)
            {
            f_entry->tunein = mem2_strdup(om_entry->tunein, MEM2_BROWSER);
                if(f_entry->tunein == NULL) //no mem
                {
                    DeleteEntryFiles(f_entry);
                    break;
                }
            }
            f_entry->type = om_entry->type;
            // the YouTube screen opens like a folder, so it looks like one
            f_entry->icon = om_entry->type == TYPE_YOUTUBE ? ICON_FOLDER : ICON_NONE;
        }
        else if(filepathLen > dirLen &&
            strncmp(browser.dir, om_entry->file, dirLen) == 0)
        {
            char folder[MAXPATHLEN];
            snprintf(folder, sizeof(folder), "%s", &om_entry->file[dirLen]);
            char * end = strchr(folder, '/');
            if(end) *end = 0; // strip end

            // check if this folder was already added
            bool matchFound = false;
            for(int i=0; i < browser.numEntries; i++)
            {
                if(browserList[i].file && strcmp(browserList[i].file, folder) == 0)
                {
                    matchFound = true;
                    break;
                }
            }

            if(!matchFound)
            {
                // add the folder
                f_entry = AddEntryFiles();

                if(!f_entry)
                    break;

                f_entry->file = mem2_strdup(folder, MEM2_BROWSER);
                if(f_entry->file == NULL) //no mem
                {
                    DeleteEntryFiles(f_entry);
                    break;
                }
                f_entry->display = mem2_strdup(folder, MEM2_BROWSER);
                if(f_entry->display == NULL) //no mem
                {
                    DeleteEntryFiles(f_entry);
                    break;
                }
                f_entry->type = TYPE_FOLDER;
                f_entry->icon = ICON_FOLDER;
            }
        }
        om_entry = om_entry->next;
    }

    // Sort the file list
    SortBrowserList(browser.numEntries);

    if(browser.lastdir[0] != 0)
        FindDirectory(); // try to find and select the last directory
    else if(findLoadedFile == 1)
        FindFile(); // try to find and select the last loaded file

    UpdateBrowser();
    return browser.numEntries;
}

static bool cancelFileLoad = false;

void CancelFileOp()
{
    cancelFileLoad = true;
}

/****************************************************************************
 * LoadFile
 *
 * Loads the file specified into the provided buffer
 ***************************************************************************/
size_t loadOffset = 0, loadSize = 0;

size_t LoadFile (char * buffer, size_t buffersize, char *filepath, bool silent)
{
    size_t readsize = 0;
    int retry = 1;
    FILE * file;
    cancelFileLoad = false;

    loadOffset = 0;

    // open the file
    while(retry)
    {
        if(!ChangeInterface(filepath, silent))
            break;

        RunWithGuiUpdates([&]()
        {
            file = fopen (filepath, "rb");

            if(!file)
                return;

            fseeko(file,0,SEEK_END);
            loadSize = ftello(file);
            fseeko(file,0,SEEK_SET);

            if(loadSize < buffersize)
            {
                while(!feof(file))
                {
                    if(!silent)
                        ShowProgress ("Loading...", loadOffset, loadSize);
                    readsize = fread (buffer + loadOffset, 1, 4096, file); // read in next chunk

                    if(readsize <= 0)
                        break; // reading finished (or failed)

                    loadOffset += readsize;

                    if(cancelFileLoad)
                    {
                        cancelFileLoad = false;
                        loadOffset = 0;
                        break;
                    }
                }
            }
            fclose (file);
            loadSize = loadOffset;
        });

        if(!file)
        {
            if(silent)
                break;

            retry = ErrorPromptRetry("Error opening file!");
            continue;
        }

        retry = 0;

        if(!silent)
            CancelAction();
    }

    if(!silent)
        CancelAction();

    size_t res = loadSize;
    loadSize = 0;
    loadOffset = 0;
    return res;
}

/****************************************************************************
 * SaveFile
 *
 * Writes the provided buffer to the specified filepath
 ***************************************************************************/
size_t SaveFile (char * buffer, char *filepath, size_t datasize, bool silent)
{
    size_t written = 0;
    size_t writesize, nextwrite;
    int retry = 1;
    FILE * file;

    if(datasize == 0)
        return 0;

    ShowAction("Saving...");

    HaltParseThread();

    while(!written && retry)
    {
        if(!ChangeInterface(filepath, silent))
            break;

        RunWithGuiUpdates([&]()
        {
            file = fopen (filepath, "wb");

            if(!file)
                return;

            while(written < datasize)
            {
                if(datasize - written > 4096) nextwrite=4096;
                else nextwrite = datasize-written;
                writesize = fwrite (buffer+written, 1, nextwrite, file);
                if(writesize != nextwrite) break; // write failure
                written += writesize;
            }
            fclose (file);
        });

        if(!file)
        {
            if(silent)
                break;

            retry = ErrorPromptRetry("Error creating file!");
            continue;
        }

        if(written != datasize) written = 0;

        if(silent)
            break;

        if(!written)
            retry = ErrorPromptRetry("Error saving file!");
    }

    CancelAction();
    return written;
}
