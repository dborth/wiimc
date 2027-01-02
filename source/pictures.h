/****************************************************************************
 * WiiMC
 *
 * pictures.h
 * Loads the picture on show and its neighbours in the background
 ***************************************************************************/

#ifndef _WIIMC_PICTURES_H_
#define _WIIMC_PICTURES_H_

#include "gui.h"

struct Picture
{
    GuiImageData *image; // NULL if the file can't be shown
    int angle;           // from the camera, clockwise
};

void OpenPictures();
void ClosePictures(); // frees everything

// Call each frame with the highlighted browser entry. Returns its picture,
// or NULL while it is loading or if it isn't a file.
const Picture *UpdatePictures(int index);

// the next (dir 1) or previous (dir -1) file, or index if there is no other
int NextPicture(int index, int dir);

#endif
