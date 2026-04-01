/**
 * @file render.h
 * @brief Terminal rendering of buffers, tiled panes, status bar, and cursor.
 * @defgroup render Rendering
 * @ingroup core
 *
 * When multiple windows are active, editorDrawRows() composites each pane's
 * buffer with independent scroll offsets; editorRefreshScreen() places the
 * hardware cursor in the focused pane only.
 *
 * @{
 */
#pragma once

#include "ze.h"
#include "buffer.h"

void editorScroll(void);
void editorDrawRows(struct abuf *ab);
void editorDrawStatusBar(struct abuf *ab);
void editorDrawMessageBar(struct abuf *ab);
void editorRefreshScreen(void);

/** @} */

