/**
 * @file terminal.h
 * @brief Raw terminal mode, key reading, and screen size utilities.
 * @defgroup terminal Terminal
 * @ingroup core
 * @{
 */
#pragma once

#include "ze.h"

void die(const char *s);
/**
 * @brief Restore the terminal, print @p fmt to stderr, and exit with status 1.
 * @param[in] fmt printf-style format string.
 */
void editorFatal(const char *fmt, ...);
void disableRawMode(void);
void enableRawMode(void);
char editorReadKey(void);
int getCursorPosition(int *rows, int *cols);
int getWindowSize(int *rows, int *cols);

/** @} */


