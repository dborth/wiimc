/****************************************************************************
 * Menu colour themes: the background, and the parts of the menus drawn in
 * the theme's colours.
 ***************************************************************************/
#ifndef _THEME_H_
#define _THEME_H_

int ThemeCount();
const char *ThemeName(int index);
int ThemeFind(const char *name);

// The theme whose colours the strips draw in
void ThemeSetColors(int theme);

#endif
