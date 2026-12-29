/**
 * @file input.h
 * @brief User input handling (prompt, cursor movement, key processing).
 * @defgroup input Input
 * @ingroup core
 *
 * Keys are dispatched on the focused buffer/window. Directory Mode bindings
 * run first, then the read-only gate, then global Scheme bindings.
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

/** Move the cursor to the start of the current line. */
void editorMoveHome(void);
/** Move the cursor to the end of the current line. */
void editorMoveEnd(void);
/** Move the cursor up by one screen. */
void editorPageUp(void);
/** Move the cursor down by one screen. */
void editorPageDown(void);
/** Delete the line under the cursor. */
void editorDeleteCurrentLine(void);
/** Delete from the cursor to the end of the current line. */
void editorDeleteToEol(void);
/**
 * @brief Quit after confirming unsaved changes.
 *
 * The first call with dirty buffers warns. A later call quits.
 */
void editorRequestQuit(void);
/** Reset the unsaved-quit confirmation after a non-quit key. */
void editorResetQuitConfirm(void);

/**
 * Dispatch one key: Directory Mode bindings, read-only gate, global bindings,
 * then printable insertion.
 */
void editorProcessKeypress(void);

/** @} */

