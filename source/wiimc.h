/****************************************************************************
 * WiiMC
 * Tantric 2009-2012
 *
 * wiimc.h
 ***************************************************************************/

#ifndef _WIIMC_H_
#define _WIIMC_H_

#define APPNAME         "WiiMC"
#define APPVERSION      "4.0.0"
#define APPFOLDER       "wiimc"

#define NOTSILENT 0
#define SILENT 1

void SetSleepTimer();
void ResetSleepTimer();
void CheckSleepTimer();

extern bool AutobootExit;
extern char loadedFile[];
extern char loadedDevice[];
extern char loadedFileDisplay[];
extern char appPath[];

#endif
