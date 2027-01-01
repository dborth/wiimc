#pragma once
#include <gccore.h>
#define WPAD_CHAN_0 0
#define WPAD_CHAN_ALL -1
#define WPAD_FMT_BTNS_ACC 1
#define WPAD_FMT_BTNS_ACC_IR 2
#ifdef __cplusplus
extern "C" {
#endif
s32 WPAD_SetDataFormat(s32 chan, s32 fmt);
s32 WPAD_SetIdleTimeout(u32 seconds);
s32 WPAD_SetVRes(s32 chan, u32 xres, u32 yres);
#ifdef __cplusplus
}
#endif
