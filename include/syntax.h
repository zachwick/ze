/**
 * @file syntax.h
 * @brief Syntax highlighting engine and language selection per buffer.
 * @defgroup syntax Syntax
 * @ingroup core
 *
 * Highlighting rules come from @c b->syntax; multi-line comment state is stored
 * per row and propagated using @c b->row[].
 *
 * @{
 */
#pragma once

#include "ze.h"

int is_separator(int c);
void editorUpdateSyntax(struct editorBuffer *b, erow *row);
int editorSyntaxToColor(int hl);
void editorSelectSyntaxHighlight(struct editorBuffer *b);

/** @} */

