// libogc2 as the menus see it, for the host preview. Nothing here touches hardware.
#pragma once
#include <stdint.h>
#include <stddef.h>
#include <stdbool.h>
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include <malloc.h>
#include <unistd.h>
#include <strings.h>
#include <sys/stat.h>
typedef uint8_t u8; typedef uint16_t u16; typedef uint32_t u32; typedef uint64_t u64;
typedef int8_t s8; typedef int16_t s16; typedef int32_t s32; typedef int64_t s64;
typedef volatile uint32_t vu32; typedef volatile uint16_t vu16; typedef volatile uint8_t vu8;
typedef float f32; typedef double f64;
#ifndef TRUE
#define TRUE 1
#define FALSE 0
#endif
typedef uint32_t lwp_t; typedef uint32_t lwpq_t; typedef uint32_t mutex_t;
#define LWP_THREAD_NULL 0xffffffff
#define LWP_MUTEX_NULL 0xffffffff
#define LWP_TQUEUE_NULL 0xffffffff
typedef struct { u8 r, g, b, a; } GXColor;
typedef struct { u32 viTVMode; u16 fbWidth, efbHeight, xfbHeight; u16 viXOrigin, viYOrigin, viWidth, viHeight; u32 xfbMode; u8 field_rendering, aa; u8 sample_pattern[12][2]; u8 vfilter[7]; } GXRModeObj;
typedef struct _gx_texobj { u32 d[8]; } GXTexObj;
typedef f32 Mtx[3][4];
#define GX_TF_RGB565 4
#define GX_TF_RGBA8 6
#define GX_TF_I8 1
#define ATTRIBUTE_ALIGN(v) __attribute__((aligned(v)))
#define ATTRIBUTE_PACKED __attribute__((packed))
#define VI_NTSC 0
#define VI_PAL 1
#define CONF_ASPECT_4_3 0
#define CONF_ASPECT_16_9 1
#define GX_VTXFMT0 0
#define GX_VTXFMT1 1
typedef struct DISC_INTERFACE_STRUCT { u32 ioType, features; bool (*startup)(struct DISC_INTERFACE_STRUCT *); bool (*isInserted)(struct DISC_INTERFACE_STRUCT *); bool (*readSectors)(struct DISC_INTERFACE_STRUCT *, u32, u32, void *); bool (*shutdown)(struct DISC_INTERFACE_STRUCT *); } DISC_INTERFACE;
typedef struct { u32 d[2]; } syswd_t_;
#ifdef __cplusplus
extern "C" {
#endif
void GX_SetCurrentGXThread(void);
s32 IOS_GetVersion(void);
u32 VIDEO_HaveComponentCable(void);
void VIDEO_SetBlack(bool black);
s32 CONF_GetProgressiveScan(void);
void DI_StopMotor(void);
u64 SYS_GetSystemTime(void);
u64 ticks_to_microsecs(u64 ticks);
int LWP_CreateThread(lwp_t *t, void *(*entry)(void *), void *arg, void *stack, u32 size, u8 prio);
int LWP_JoinThread(lwp_t t, void **value);
int LWP_ResumeThread(lwp_t t);
int LWP_SuspendThread(lwp_t t);
int LWP_ThreadIsSuspended(lwp_t t);
lwp_t LWP_GetSelf(void);
void LWP_SetThreadPriority(lwp_t t, u32 prio);
void LWP_YieldThread(void);
int LWP_MutexInit(mutex_t *m, bool recursive);
int LWP_MutexLock(mutex_t m);
int LWP_MutexUnlock(mutex_t m);
int LWP_MutexDestroy(mutex_t m);
void DCFlushRange(void *p, u32 len);
void DCInvalidateRange(void *p, u32 len);
s32 CONF_GetAspectRatio(void);
#ifdef __cplusplus
}
#endif
#ifdef __cplusplus
extern "C" {
#endif
extern DISC_INTERFACE __io_wiidvd;
bool DI_CheckDVDSupport(void);
#ifdef __cplusplus
}
#endif
#include <wiiuse/wpad.h>
#include <ogc/lwp_watchdog.h>
