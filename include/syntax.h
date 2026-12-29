/**
 * @file syntax.h
 * @brief Syntax highlighting engine and language selection per buffer.
 * @defgroup syntax Syntax
 * @ingroup core
 *
 * Highlighting rules come from @c b->syntax; multi-line comment state is stored
 * per row and propagated using @c b->row[]. Language definitions are registered
 * at runtime (typically from Scheme plugins) rather than compiled into a static table.
 *
 * @{
 */
#pragma once

#include "ze.h"

int is_separator(int c);
void editorUpdateSyntax(struct editorBuffer *b, erow *row);
int editorSyntaxToColor(int hl);
void editorSelectSyntaxHighlight(struct editorBuffer *b);

/**
 * @brief Non-zero if @a filename matches any pattern in @a filematch.
 *
 * A pattern that starts with @c '.' is an extension compare; otherwise it is a
 * substring of @a filename.
 */
int editorSyntaxFilenameMatches(const char *filename, char **filematch);

/**
 * @brief Register or replace a language definition; takes ownership of heap strings.
 *
 * @return Pointer to the registry entry, or NULL on failure.
 */
struct editorSyntax *editorSyntaxRegister(char *filetype, char **filematch,
                                          char **keywords, char *line_comment,
                                          char *block_start, char *block_end,
                                          int flags);

/** Re-select highlighting for every open buffer that has a filename. */
void editorSyntaxRehighlightAll(void);

/** Number of registered languages. */
int editorSyntaxCount(void);

/** Filetype name at @a index, or NULL if out of range. */
const char *editorSyntaxFiletype(int index);

/** Free the runtime registry. */
void editorSyntaxShutdown(void);

/**
 * @brief Load a syntax plugin for @a filename when the registry has no match.
 *
 * Implemented in plugins.c. Safe to call when no plugins were discovered.
 */
void pluginsEnsureSyntaxForFilename(const char *filename);

/** @} */
