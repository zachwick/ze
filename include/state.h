/**
 * @file state.h
 * @brief Multi-buffer helpers, split layout, and focus management.
 *
 * The global @ref editorConfig "E" holds up to two @ref editorBuffer instances
 * and up to two @ref editorWindow panes. At most one split is supported
 * (vertical or horizontal). Use editor_current_buffer() and
 * editor_focused_window() to resolve the active pane for input and rendering.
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
 * @brief Create a side-by-side split with a new empty buffer; focus the new pane.
 */
void editor_split_vertical(void);

/**
 * @brief Create a stacked split with a new empty buffer; focus the new pane.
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
 * @brief Non-zero if any loaded buffer has unsaved changes (quit guard).
 */
int editor_any_buffer_dirty(void);

/**
 * @brief When split, close the focused pane if its buffer is not dirty and unsplit.
 *
 * The remaining document is kept in @c buffers[0] so a later split does not
 * discard it.
 * @return 0 if the pane was closed, 1 if not split (no-op), 2 if the buffer is dirty.
 */
int editor_try_close_window(void);

/**
 * @brief Free every buffer's rows and filename before process exit.
 */
void editor_shutdown(void);

/** @} */

