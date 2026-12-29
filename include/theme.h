/**
 * @file theme.h
 * @brief Named highlight-color themes and the active color lookup.
 * @defgroup theme Color themes
 * @ingroup core
 *
 * Themes map each @ref editorHighlight class to a terminal color. Scheme plugins
 * register themes with @c register-theme!; rendering reads the active theme.
 *
 * @{
 */
#pragma once

#include "ze.h"

/** Sentinel color meaning the terminal's default foreground. */
#define THEME_COLOR_DEFAULT (-1)

/**
 * @brief Map a highlight class to the active theme's color.
 *
 * @param[in] hl One of the @c HL_* constants.
 * @return Palette index 0–255, or @c THEME_COLOR_DEFAULT when no theme is active
 *         or the class has no assigned color.
 */
int editorThemeColor(int hl);

/**
 * @brief Background color of the active theme.
 * @return Palette index 0–255, or @c THEME_COLOR_DEFAULT when no theme is active
 *         or the theme leaves the background unset.
 */
int editorThemeBackground(void);

/** Number of highlight classes stored in a theme. */
#define THEME_CLASS_COUNT (HL_DIRECTORY + 1)

/**
 * @brief Register or replace a theme; takes ownership of @p name on every path.
 *
 * @p colors must hold @c THEME_CLASS_COUNT entries, one per highlight class.
 * @p background is a palette index or @c THEME_COLOR_DEFAULT.
 * The first registered theme becomes active. Replacing a theme updates colors
 * and background in place.
 *
 * @return 0 on success, -1 on failure.
 */
int editorThemeRegister(char *name, const int *colors, int background);

/** Activate a registered theme by name. @return 0 on success, -1 if unknown. */
int editorThemeActivate(const char *name);

/** Number of registered themes. */
int editorThemeCount(void);

/** Theme name at @a index, or NULL if out of range. */
const char *editorThemeName(int index);

/** Free the runtime theme registry. */
void editorThemeShutdown(void);

/** @} */
