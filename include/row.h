/**
 * @file row.h
 * @brief Row data structure manipulation and conversions.
 * @defgroup row Rows
 * @ingroup core
 *
 * Row helpers take an explicit @ref editorBuffer pointer so the same code can
 * update any logical buffer (e.g. when drawing a non-focused pane).
 *
 * @{
 */
#pragma once

#include "ze.h"

int editorRowCxToRx(erow *row, int cx);
int editorRowRxToCx(erow *row, int rx);
void editorUpdateRow(struct editorBuffer *b, erow *row);
void editorInsertRow(struct editorBuffer *b, int at, char *s, size_t len);
void editorFreeRow(erow *row);
void editorDelRow(struct editorBuffer *b, int at);
void editorRowInsertChar(struct editorBuffer *b, erow *row, int at, int c);
void editorRowAppendString(struct editorBuffer *b, erow *row, char *s, size_t len);
void editorRowDelChar(struct editorBuffer *b, erow *row, int at);
void editorDelRowAtChar(struct editorBuffer *b, erow *row, int at);

/** @} */

