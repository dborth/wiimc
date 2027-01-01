#pragma once
#include <gccore.h>
#ifdef __cplusplus
extern "C" {
#endif
u64 gettime(void);
u32 gettick(void);
u32 diff_sec(u64 start, u64 end);
u32 diff_msec(u64 start, u64 end);
u32 diff_usec(u64 start, u64 end);
u64 ticks_to_millisecs(u64 ticks);
#ifdef __cplusplus
}
#endif
