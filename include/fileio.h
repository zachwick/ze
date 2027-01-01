/**
 * @file fileio.h
 * @brief File and directory loading/saving utilities.
 * @defgroup fileio File I/O
 * @ingroup core
 * @{
 */
#pragma once

#include "ze.h"

/**
 * Serialize buffer contents to a heap-allocated string with newline separators.
 * @param b      Buffer to read (often editor_current_buffer()).
 * @param buflen Output: byte length of the returned string.
 * @return Newly allocated buffer, or NULL on allocation failure when @a buflen > 0.
 */
char* editorRowsToString(struct editorBuffer *b, int *buflen);

/**
 * Open a path into the focused buffer (prompts if @a filename is NULL).
 * Preserves split layout; does not re-run full initEditor().
 */
void editorOpen(char *filename);

/**
 * Replace the focused buffer with a directory listing for @a filename.
 * Used when directory mode enters a subdirectory.
 */
void editorOpenDirectoryHere(char *filename);

/**
 * Create or reuse the Guile REPL scratch buffer and show it in a pane.
 */
void editorOpenRepl(void);

/** Save the focused buffer to its filename, prompting if necessary. */
void editorSave(void);

/** @} */

