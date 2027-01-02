/****************************************************************************
 * WiiMC
 * Tantric 2009-2012
 *
 * fileop.h
 *
 * File operations
 ****************************************************************************/

#ifndef _FILEOP_H_
#define _FILEOP_H_

#include <gccore.h>
#include <stdio.h>
#include <string.h>
#include <ogcsys.h>
#include <unistd.h>
#include "filebrowser.h"
#include "drivers/FileSystemDriver.h"

// WiiMC's own device types, after the driver's
enum
{
    DEVICE_FTP = DEVICE_LENGTH,
    DEVICE_INTERNET
};


void ArmDeviceChecking();
void UpdateDeviceCheckingArm();
void RequestStopDeviceChecking();
void StopDeviceChecking();
void HaltParseThread();
const char *CopyEntryArt(BROWSERENTRY *entry, char *image, char *xml, size_t size);
void SetEntryImage(const char *file, const char *image);
void CancelFileOp();
bool FindDevice(char * filepath, int * device);
int ShareNumber(const char * path);
bool IsDeviceRoot(char * path);
bool IsOnlineMediaPath(char *path);
void CleanupPath(char * path);
char *GetPartitionLabel(char *path);
void GetFullPath(BROWSERENTRY *entry, char *path);
void FindAppPath();
bool DVDInserted();
bool ChangeInterface(int device, bool silent);
bool ChangeInterface(char * filepath, bool silent);
void CreateLoadPath(char * origpath);
void StripExt(char* string);
void GetExt(char *file, char *ext);
bool IsPlaylistExt(char *ext);
bool IsVideoExt(char *ext);
bool IsAudioExt(char *ext);
bool IsImageExt(char *ext);
bool IsAllowedExt(char *ext);
bool IsAllowedProtocol(char *file);
bool IsInternetStream(char *file);
bool IsHttpUrl(const char *file);
void FindFile();
void FindDirectory();
bool ParseDone();
int ParseDirectory();
int ParsePlaylistFile();
int ParseOnlineMedia();
size_t LoadFile (char * buffer, size_t buffersize, char *filepath, bool silent);
size_t SaveFile (char * buffer, char *filepath, size_t datasize, bool silent);

extern u64 dvdLastUsed;
extern int findLoadedFile;
extern bool selectLoadedFile;
extern bool foundArt;
extern size_t loadOffset, loadSize;

int ParseJPEG();
extern "C" void UpdateDeviceName(char *path);

#endif
