/****************************************************************************
 * WiiMC
 *
 * picdecode.h
 * JPEG files to RGBA8, fitted into a box
 ***************************************************************************/

#ifndef _WIIMC_PICDECODE_H_
#define _WIIMC_PICDECODE_H_

#include <stdint.h>
#include <stddef.h>

// The EXIF orientation as a clockwise angle: 0, 90, 180 or 270
int JpegAngle(const uint8_t *data, size_t size);

// Decodes a JPEG to fit a boxW x boxH area once it is turned by angle.
// Returns a malloc'd row-major RGBA8 image, or NULL if it can't be read.
uint8_t *DecodeJpegFitted(const uint8_t *data, size_t size, int angle,
    int boxW, int boxH, int *width, int *height);

#endif
