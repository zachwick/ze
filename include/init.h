/**
 * @file init.h
 * @brief Startup initialization of buffers, tiling, and terminal dimensions.
 * @defgroup init Initialization
 * @ingroup core
 * @{
 */
#pragma once

/**
 * @brief Reset or create initial editor state: query terminal size, one buffer, one full-size window.
 *
 * Does not enable raw mode; call after enableRawMode() so @c orig_termios is valid.
 * Establishes @c E.term_rows / @c E.term_cols, a single empty buffer, and
 * editor_layout_recompute() for an unsplit layout.
 */
void initEditor(void);

/**
 * @brief Free editor-owned heap memory before process exit.
 */
void editor_quit(void);

/** @} */

