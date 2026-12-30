/**
 * @file hooks.h
 * @brief Scheme hook integration points invoked during I/O events.
 * @defgroup hooks Hooks
 * @ingroup core
 *
 * Hooks operate on the @em focused buffer (same as editor_open/save targets).
 *
 * @{
 */
#pragma once

#include "ze.h"
#include <libguile.h>

/** Called before reading a directory listing into the focused buffer. */
void preDirOpenHook(void);
/** Called after reading a directory listing; provides file count. */
void postDirOpenHook(int num_files);
/** Called before opening a regular file into the focused buffer. */
void preFileOpenHook(void);
/** Called after a file has been read into the focused buffer. */
void postFileOpenHook(void);
/** Called before saving the focused buffer to disk. */
void editorPreSaveHook(void);
/** Called after saving the focused buffer to disk. */
void editorPostSaveHook(void);
/**
 * @brief Abort startup unless every required hook is a bound Scheme procedure.
 *
 * Required names: @c preSaveHook, @c postSaveHook, @c preDirOpenHook,
 * @c postDirOpenHook, @c preFileOpenHook, and @c postFileOpenHook.
 */
void hooksRequireConfigured(void);

/** @} */

