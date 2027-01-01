#pragma once
#include <gccore.h>
#define CONF_LANG_JAPANESE 0
#define CONF_LANG_ENGLISH 1
#define CONF_LANG_GERMAN 2
#define CONF_LANG_FRENCH 3
#define CONF_LANG_SPANISH 4
#define CONF_LANG_ITALIAN 5
#define CONF_LANG_DUTCH 6
#define CONF_LANG_SIMP_CHINESE 7
#define CONF_LANG_TRAD_CHINESE 8
#define CONF_LANG_KOREAN 9
#ifdef __cplusplus
extern "C" {
#endif
s32 CONF_GetLanguage(void);
s32 CONF_GetScreenSaverMode(void);
#ifdef __cplusplus
}
#endif
