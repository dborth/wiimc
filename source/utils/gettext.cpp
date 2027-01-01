/****************************************************************************
 * WiiMC
 *
 * gettext.cpp
 * Picks the message catalog of the chosen language
 ***************************************************************************/

#include <gctypes.h>

#include "gettext.h"
#include "filelist.h"
#include "settings.h"
#include "libgui/GuiTextTranslator.h"

bool LoadLanguage()
{
    const u8 *catalog;
    u32 size;

    switch(WiiSettings.language)
    {
        case LANG_JAPANESE: catalog = jp_mo; size = jp_mo_size; break;
        case LANG_ENGLISH: catalog = en_mo; size = en_mo_size; break;
        case LANG_GERMAN: catalog = de_mo; size = de_mo_size; break;
        case LANG_FRENCH: catalog = fr_mo; size = fr_mo_size; break;
        case LANG_SPANISH: catalog = es_mo; size = es_mo_size; break;
        case LANG_ITALIAN: catalog = it_mo; size = it_mo_size; break;
        case LANG_DUTCH: catalog = nl_mo; size = nl_mo_size; break;
        case LANG_SIMP_CHINESE: catalog = zh_cn_mo; size = zh_cn_mo_size; break;
        case LANG_TRAD_CHINESE: catalog = zh_tw_mo; size = zh_tw_mo_size; break;
        case LANG_KOREAN: catalog = ko_mo; size = ko_mo_size; break;
        default: return false;
    }

    return textTranslator->loadLanguage(catalog, size);
}

const char *gettext(const char *msgid)
{
    return textTranslator->getText(msgid);
}
