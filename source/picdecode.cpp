/****************************************************************************
 * WiiMC
 *
 * picdecode.cpp
 * JPEG files to RGBA8, fitted into a box
 ***************************************************************************/

#include <setjmp.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <jpeglib.h>

#include "picdecode.h"

// A progressive JPEG is held whole in memory while it is decoded, at 3 to 6
// bytes a pixel
#define MAX_PROGRESSIVE_PIXELS (6*1000*1000)

static unsigned Get(const uint8_t *p, int bytes, bool little)
{
    unsigned v = 0;

    for(int i = 0; i < bytes; i++)
        v = (v << 8) | p[little ? bytes - 1 - i : i];
    return v;
}

int JpegAngle(const uint8_t *data, size_t size)
{
    size_t pos = 2;

    // the markers ahead of the image data, looking for APP1 "Exif"
    while(pos + 4 <= size && data[pos] == 0xFF && data[pos+1] != 0xDA)
    {
        size_t len = Get(data + pos + 2, 2, false);

        if(len < 2 || len > size - pos - 2)
            break;

        if(data[pos+1] == 0xE1 && len >= 16 && memcmp(data + pos + 4, "Exif\0\0", 6) == 0)
        {
            const uint8_t *tiff = data + pos + 10;
            size_t tiffLen = len - 8;
            bool little = tiff[0] == 'I';
            size_t ifd = Get(tiff + 4, 4, little);

            if(ifd > tiffLen - 2)
                return 0;

            unsigned count = Get(tiff + ifd, 2, little);

            for(unsigned i = 0; i < count; i++)
            {
                size_t entry = ifd + 2 + i * 12;

                if(entry + 12 > tiffLen)
                    break;

                if(Get(tiff + entry, 2, little) != 0x0112)
                    continue;

                switch(Get(tiff + entry + 8, 2, little))
                {
                    case 3: case 4: return 180;
                    case 5: case 6: return 90;
                    case 7: case 8: return 270;
                    default: return 0;
                }
            }
            return 0;
        }
        pos += 2 + len;
    }
    return 0;
}

struct ErrorMgr
{
    jpeg_error_mgr pub;
    jmp_buf jump;
};

// the library's own handler calls exit()
static void ErrorExit(j_common_ptr cinfo)
{
    longjmp(((ErrorMgr *)cinfo->err)->jump, 1);
}

static void Silent(j_common_ptr) {}

uint8_t *DecodeJpegFitted(const uint8_t *data, size_t size, int angle,
    int boxW, int boxH, int *width, int *height)
{
    jpeg_decompress_struct cinfo;
    ErrorMgr err;
    // volatile: set after setjmp and freed after a longjmp
    uint8_t * volatile out = NULL;
    uint8_t * volatile row = NULL;
    uint32_t * volatile sum = NULL;

    cinfo.err = jpeg_std_error(&err.pub);
    err.pub.error_exit = ErrorExit;
    err.pub.output_message = Silent;

    if(setjmp(err.jump))
    {
        jpeg_destroy_decompress(&cinfo);
        free(out);
        free(row);
        free(sum);
        return NULL;
    }

    jpeg_create_decompress(&cinfo);
    jpeg_mem_src(&cinfo, (unsigned char *)data, size);
    jpeg_read_header(&cinfo, TRUE);

    if(jpeg_has_multiple_scans(&cinfo) &&
        (uint64_t)cinfo.image_width * cinfo.image_height > MAX_PROGRESSIVE_PIXELS)
        longjmp(err.jump, 1);

    if(angle == 90 || angle == 270)
    {
        int t = boxW;
        boxW = boxH;
        boxH = t;
    }

    // the final size: the source shrunk to fit, never enlarged
    uint64_t srcW = cinfo.image_width, srcH = cinfo.image_height;
    uint32_t dstW = srcW, dstH = srcH;

    if(srcW > (uint64_t)boxW || srcH > (uint64_t)boxH)
    {
        if(srcW * boxH > srcH * boxW)
        {
            dstW = boxW;
            dstH = srcH * boxW / srcW;
        }
        else
        {
            dstH = boxH;
            dstW = srcW * boxH / srcH;
        }
        if(dstW < 1) dstW = 1;
        if(dstH < 1) dstH = 1;
    }

    // let the library do most of the shrinking
    cinfo.scale_num = 1;
    cinfo.scale_denom = 1;
    while(cinfo.scale_denom < 8 && srcW / (cinfo.scale_denom * 2) >= dstW &&
        srcH / (cinfo.scale_denom * 2) >= dstH)
        cinfo.scale_denom *= 2;

    cinfo.out_color_space = JCS_RGB;
    jpeg_start_decompress(&cinfo);

    uint32_t inW = cinfo.output_width, inH = cinfo.output_height;
    out = (uint8_t *)malloc((size_t)dstW * dstH * 4);
    row = (uint8_t *)malloc((size_t)inW * 3);
    sum = (uint32_t *)calloc(dstW, 4 * sizeof(uint32_t));

    if(!out || !row || !sum)
        longjmp(err.jump, 1);

    // average the source pixels that fall in each destination pixel
    uint32_t dy = 0;

    while(cinfo.output_scanline < inH)
    {
        uint32_t y = cinfo.output_scanline;
        JSAMPROW rows[1] = { row };
        jpeg_read_scanlines(&cinfo, rows, 1);

        for(uint32_t x = 0; x < inW; x++)
        {
            uint32_t *s = &sum[(uint64_t)x * dstW / inW * 4];
            s[0] += row[x*3];
            s[1] += row[x*3+1];
            s[2] += row[x*3+2];
            s[3]++;
        }

        if(y + 1 < inH && (uint64_t)(y + 1) * dstH / inH == dy)
            continue;

        for(uint32_t x = 0; x < dstW; x++)
        {
            uint32_t *s = &sum[x*4];
            uint8_t *p = &out[((size_t)dy * dstW + x) * 4];
            p[0] = s[0] / s[3];
            p[1] = s[1] / s[3];
            p[2] = s[2] / s[3];
            p[3] = 255;
        }
        memset(sum, 0, (size_t)dstW * 4 * sizeof(uint32_t));
        dy++;
    }

    jpeg_finish_decompress(&cinfo);
    jpeg_destroy_decompress(&cinfo);
    free(row);
    free(sum);
    *width = dstW;
    *height = dstH;
    return out;
}
