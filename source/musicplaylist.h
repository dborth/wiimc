/****************************************************************************
 * WiiMC
 * Tantric 2009-2012
 *
 * musicplaylist.h
 *
 * Music playlist
 ****************************************************************************/

#ifndef _MUSICPLAYLIST_H_
#define _MUSICPLAYLIST_H_

// Better move this later
LISTENTRY * VideoPlaylistGetNextShuffle();

LISTENTRY * MusicPlaylistGetNextShuffle();
int MusicPlaylistLoad();
LISTENTRY * MusicPlaylistFindIndex(char *path);
bool MusicPlaylistFind(BROWSERENTRY *index);
bool MusicPlaylistEnqueue(BROWSERENTRY *index);
void MusicPlaylistDequeue(BROWSERENTRY *index);

#endif
