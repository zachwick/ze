/**
 * @file state.h
 * @brief Multi-buffer helpers, split layout, and focus management.
 *
 * The global @ref editorConfig "E" holds up to @c ZE_MAX_BUFFERS open buffers
 * and up to two @ref editorWindow panes. At most one split is supported
 * (vertical or horizontal). Each pane stores the index of the buffer it shows.
 * Use editor_current_buffer() and editor_focused_window() to resolve the
 * active pane for input and rendering.
 *
 * @defgroup state State and window layout
 * @ingroup core
 * @{
 */

#pragma once

#include "ze.h"

/**
 * @brief Buffer shown in the focused pane (receives edits and open/save).
 */
struct editorBuffer *editor_current_buffer(void);

/**
 * @brief Geometry and buffer binding for the focused pane.
 */
struct editorWindow *editor_focused_window(void);

/**
 * @brief Zero-initialize a buffer struct (does not free prior row storage).
 */
void editor_buffer_init(struct editorBuffer *b);

/**
 * @brief Free all rows and filename for a buffer; reset cursor and dirty flag.
 */
void editor_buffer_clear(struct editorBuffer *b);

/**
 * @brief Recompute @c windows[] from @c term_rows, @c term_cols, and @c split_axis.
 */
void editor_layout_recompute(void);

/**
 * @brief Create a side-by-side split showing the current buffer; focus the new pane.
 */
void editor_split_vertical(void);

/**
 * @brief Create a stacked split showing the current buffer; focus the new pane.
 */
void editor_split_horizontal(void);

/**
 * @brief Advance focus to the next window (wraps).
 */
void editor_next_window(void);

/**
 * @brief Move focus to the previous window (wraps).
 */
void editor_prev_window(void);

/**
 * @brief Show the next open buffer in the focused window (wraps).
 */
void editor_next_buffer(void);

/**
 * @brief Show the previous open buffer in the focused window (wraps).
 */
void editor_prev_buffer(void);

/**
 * @brief Index of an already open buffer with this filename, or -1.
 */
int editor_find_buffer_by_filename(const char *filename);

/**
 * @brief Index of the Guile REPL buffer, or -1 if none is loaded.
 */
int editor_find_repl_buffer(void);

/**
 * @brief Non-zero if the focused buffer is an empty unnamed scratch buffer.
 */
int editor_focused_buffer_is_unused(void);

/**
 * @brief Increment @p b's dirty counter unless it is a REPL buffer.
 */
void editor_buffer_mark_dirty(struct editorBuffer *b);

/**
 * @brief Non-zero when the cursor is inside the REPL input region.
 */
int editor_repl_cursor_in_input(struct editorBuffer *b);

/**
 * @brief Move the cursor to the end of the REPL buffer when it is in the transcript.
 */
void editor_repl_ensure_input_cursor(void);

/**
 * @brief Index of a window currently showing @p buffer_idx, or -1.
 */
int editor_window_showing_buffer(int buffer_idx);

/**
 * @brief Append a new empty buffer.
 * @return New buffer index, or -1 if the pool is full.
 */
int editor_add_buffer(void);

/**
 * @brief Drop the last buffer slot after a failed open.
 */
void editor_discard_last_buffer(void);

/**
 * @brief Close the focused buffer and keep the window open.
 *
 * A dirty buffer is left loaded. Closing the last buffer clears it in place.
 * Otherwise the focused window shows the previous buffer in the cyclic list.
 *
 * @return 0 if the buffer was closed, 1 if it is dirty and was kept.
 */
int editor_close_buffer(void);

/**
 * @brief Point the focused window at @p buffer_idx.
 */
void editor_show_buffer(int buffer_idx);

/**
 * @brief Non-zero if any loaded buffer has unsaved changes (quit guard).
 */
int editor_any_buffer_dirty(void);

/**
 * @brief When split, close the focused pane and keep every open buffer.
 * @return 0 if the pane was closed, 1 if not split (no-op).
 */
int editor_try_close_window(void);

/**
 * @brief Free every loaded buffer's rows and filename before process exit.
 */
void editor_shutdown(void);

/** @} */

