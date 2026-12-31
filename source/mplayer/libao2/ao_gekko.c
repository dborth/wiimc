/*
   ao_gekko.c - MPlayer audio driver for Wii

   Copyright (C) 2008 dhewg
   Improved by Tantric, rodries and Extrems

   This library is free software; you can redistribute it and/or
   modify it under the terms of the GNU Lesser General Public
   License as published by the Free Software Foundation; either
   version 2 of the License, or (at your option) any later version.

   This library is distributed in the hope that it will be useful,
   but WITHOUT ANY WARRANTY; without even the implied warranty of
   MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
   Lesser General Public License for more details.

   You should have received a copy of the GNU Lesser General Public
   License along with this library; if not, write to the
   Free Software Foundation, Inc., 51 Franklin Street, Fifth Floor,
   Boston, MA 02110-1301 USA.
*/


#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <limits.h>
#include <ogcsys.h>

#include "config.h"
#include "libaf/af.h"
#include "libaf/af_format.h"
#include "audio_out.h"
#include "audio_out_internal.h"
#include "mp_msg.h"
#include "help_mp.h"
#include "osdep/ave-rvl.h"
#include "../../mediaaudio.h"

/* libaf/af.h had this until trunk dropped it */
#define clamp(a,min,max) (((a)>(max))?(max):(((a)<(min))?(min):(a)))

#define BUFFER_SIZE     MEDIA_AUDIO_BLOCK_SIZE
#define BUFFER_COUNT    MEDIA_AUDIO_BLOCK_COUNT

#define HW_CHANNELS     2

#define PAN_CENTER      0.7071067811865475f     // sqrt(1/2)
#define PAN_SIDE        0.871779788708134f      // sqrt(19/25)
#define PAN_SIDE_INV    0.4898979485566356f     // sqrt(6/25)

#define PHASE_SHF       0.25f                   // "90 degrees"
#define PHASE_SHF_INV   0.75f

static const ao_info_t info = {
    "gekko audio output",
    "gekko",
    "Team Twiizers",
    ""
};

LIBAO_EXTERN(gekko)

static int request_size = BUFFER_SIZE;
static float request_mult = 1.0;
static ao_control_vol_t volume = { 0x8E, 0x8E };

static int control(int cmd, void *arg)
{
    switch (cmd)
    {
        case AOCONTROL_QUERY_FORMAT:
            return CONTROL_TRUE;
        case AOCONTROL_GET_VOLUME:
        case AOCONTROL_SET_VOLUME:
        {
            ao_control_vol_t *vol = (ao_control_vol_t *)arg;

            if (cmd == AOCONTROL_SET_VOLUME)
            {
                volume.left = (vol->left / 100.0) * 0xFF;
                volume.right = (vol->right / 100.0) * 0xFF;

                VIWriteI2CRegister8(AVE_AI_VOLUME, clamp(volume.left, 0x00, 0xFF));
                VIWriteI2CRegister8(AVE_AI_VOLUME + 1, clamp(volume.right, 0x00, 0xFF));
            }

            vol->left = (volume.left / 0xFF) * 100.0;
            vol->right = (volume.right / 0xFF) * 100.0;

            return CONTROL_OK;
        }
        default:
            return CONTROL_UNKNOWN;
    }
}

void reinit_audio(void)
{
    MediaAudio_Attach();
}

extern bool use32kHz;

static int init(int rate, int channels, int format, int flags)
{
    ao_data.samplerate = use32kHz ? 32000 : 48000;
    ao_data.channels = clamp(channels, 2, 6);
    ao_data.format = AF_FORMAT_S16_NE;
    ao_data.bps = ao_data.channels * ao_data.samplerate * sizeof(s16);
    request_mult = (float)ao_data.channels / HW_CHANNELS;
    request_size = BUFFER_SIZE * request_mult;
    ao_data.buffersize = request_size * BUFFER_COUNT;
    ao_data.outburst = request_size;

    MediaAudio_Open(ao_data.samplerate);

    return CONTROL_TRUE;
}

static void reset(void)
{
    MediaAudio_Reset();
}

static void uninit(int immed)
{
    MediaAudio_Close();
}

static void audio_pause(void)
{
    MediaAudio_Pause();
}

static void audio_resume(void)
{
    MediaAudio_Resume();
}

static int get_space(void)
{
    return ((BUFFER_SIZE * (BUFFER_COUNT - 2)) - MediaAudio_GetBufferedBytes()) * request_mult;
}

static inline void copy_channels(s16 *dst, s16 *src, int len, int processed, int remaining)
{
    s32 left=0, right=0;
    int cws=0, crs=0;
    int prs = -1, nrs = 1;
    int top = len - 1;

    for (int counter = 0; counter < len; ++counter)
    {
        if (ao_data.channels > 1)
        {
            left = src[crs];
            right = src[crs + 1];
        }
        else
        {
            left = right = src[crs];
        }


        switch (ao_data.channels)
        {
            case 6:
            case 5:
                // Left rear
                left += ((src[crs + 2] * PHASE_SHF_INV) + (src[nrs + 2] * PHASE_SHF)) * PAN_SIDE;
                right += ((src[crs + 2] * PHASE_SHF_INV) + (src[prs + 2] * PHASE_SHF)) * PAN_SIDE_INV;

                // Right rear
                left += ((src[crs + 3] * PHASE_SHF_INV) + (src[nrs + 3] * PHASE_SHF)) * PAN_SIDE_INV;
                right += ((src[crs + 3] * PHASE_SHF_INV) + (src[prs + 3] * PHASE_SHF)) * PAN_SIDE;

                // Center front
                left += src[crs + 4] * PAN_CENTER;
                right += src[crs + 4] * PAN_CENTER;
                break;
            case 4:
                // Center rear
                left += ((src[crs + 2] * PHASE_SHF_INV) + (src[nrs + 2] * PHASE_SHF)) * PAN_CENTER;
                right += ((src[crs + 2] * PHASE_SHF_INV) + (src[prs + 2] * PHASE_SHF)) * PAN_CENTER;

                // Center front
                left += src[crs + 3] * PAN_CENTER;
                right += src[crs + 3] * PAN_CENTER;
                break;
        }

        dst[cws++] = clamp(right, SHRT_MIN, SHRT_MAX);
        dst[cws++] = clamp(left, SHRT_MIN, SHRT_MAX);

        crs += ao_data.channels;
        prs++;
        nrs++;
    }
}

static int play(void *data, int remaining, int flags)
{
    int processed = 0;
    int samples = BUFFER_SIZE / (sizeof(s16) * HW_CHANNELS);
    s16 *source = (s16 *)data;

    while (remaining >= request_size && get_space() >= request_size)
    {
        copy_channels((s16 *)MediaAudio_GetWriteBuffer(), source, samples, processed, remaining);
        MediaAudio_CommitWrite();

        processed += request_size;
        source += request_size / sizeof(s16);
        remaining -= request_size;
    }

    // only what is short of a block: the rest waits for space in the ring
    if ((flags & AOPLAY_FINAL_CHUNK) && remaining > 0 && remaining < request_size)
    {
        samples = remaining / (sizeof(s16) * ao_data.channels);
        s16 *block = (s16 *)MediaAudio_GetWriteBuffer();
        memset(block, 0, BUFFER_SIZE);
        copy_channels(block, source, samples, processed, 0);
        MediaAudio_CommitWrite();

        processed += remaining;
    }

    MediaAudio_Play();
    return processed;
}

static float get_delay(void)
{
    return (float)(MediaAudio_GetDelayBytes() * request_mult) / (float)ao_data.bps;
}
