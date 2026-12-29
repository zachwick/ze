/**
 * @file input.h
 * @brief User input handling (prompt, cursor movement, key processing).
 * @defgroup input Input
 * @ingroup core
 *
 * Built-in keys operate on the focused buffer/window. Splitting and focus
 * cycling are handled in editorProcessKeypress() (see also state.h).
 *
 * @{
 */
#pragma once

#include "ze.h"

/**
 * @param prompt   printf-style format with one @c %s for the typed fragment.
 * @param callback Optional; invoked after each key with (buffer, last_key).
 * @return Heap-allocated input string, or NULL on Escape.
 */
char* editorPrompt(char *prompt, void (*callback)(char *, int));

/** Move the cursor in the focused buffer (arrow-key semantics). */
void editorMoveCursor(char key);

/**
 * Dispatch one key: Scheme bindings first, then built-in editor commands.
 * Quit with @c C-q checks editor_any_buffer_dirty().
 */
void editorProcessKeypress(void);

/** @} */

