/**
 * @file row.c
 * @brief Row insert/delete/update; all mutating paths take an explicit @ref editorBuffer.
 * @ingroup row
 */
#include <stdlib.h>
#include <string.h>

#include "ze.h"
#include "syntax.h"

/**
 * @brief Convert an index in characters (cx) to a render index (rx).
 * @ingroup row
 *
 * Accounts for tabs expanding to @c ZE_TAB_STOP columns.
 *
 * @param[in] row Row whose data to measure. Must be non-NULL.
 * @param[in] cx Character index within @p row (0..size).
 * @return Render column index corresponding to @p cx.
 * @sa editorRowRxToCx()
 */
int editorRowCxToRx(erow *row, int cx) {
  int rx = 0;
  for (int j = 0; j < cx; j++) {
    if (row->chars[j] == '\t') {
      rx += (ZE_TAB_STOP - 1) - (rx % ZE_TAB_STOP);
    }
    rx++;
  }
  return rx;
}

/**
 * @brief Convert a render index (rx) to a character index (cx).
 * @ingroup row
 *
 * Inverse of editorRowCxToRx(), handling tab expansion.
 *
 * @param[in] row Row whose data to measure. Must be non-NULL.
 * @param[in] rx Render column index (0..rsize).
 * @return Character index corresponding to @p rx.
 * @sa editorRowCxToRx()
 */
int editorRowRxToCx(erow *row, int rx) {
  int cur_rx = 0;
  int cx;
  for (cx = 0; cx < row->size; cx++) {
    if (row->chars[cx] == '\t') {
      cur_rx += (ZE_TAB_STOP - 1) - (cur_rx % ZE_TAB_STOP);
    }
    cur_rx++;
    if (cur_rx > rx) {
      return cx;
    }
  }
  return cx;
}

/**
 * @brief Recompute `render`, `rsize`, and syntax highlighting for a row.
 * @ingroup row
 */
void editorUpdateRow(struct editorBuffer *b, erow *row) {
  int tabs = 0;
  for (int j = 0; j < row->size; j++) {
    if (row->chars[j] == '\t') {
      tabs++;
    }
  }
  free(row->render);
  row->render = malloc(row->size + tabs * (ZE_TAB_STOP - 1) + 1);
  int idx = 0;
  for (int j = 0; j < row->size; j++) {
    if (row->chars[j] == '\t') {
      row->render[idx++] = ' ';
      while (idx % ZE_TAB_STOP != 0) {
        row->render[idx++] = ' ';
      }
    } else {
      row->render[idx++] = row->chars[j];
    }
  }
  row->render[idx] = '\0';
  row->rsize = idx;
  editorUpdateSyntax(b, row);
}

/**
 * @brief Insert a new row at position `at` initialized from a string.
 * @ingroup row
 *
 * Shifts rows after @p at, initializes the new row's fields, and updates
 * indexes and dirty state. Copies exactly @p len bytes from @p s and appends a
 * NUL terminator.
 *
 * Ownership: @p s is not owned and is not modified. The new row holds its own
 * NUL-terminated copy.
 *
 * @param[in] at Destination index in [0, E.numrows]. Out-of-range is ignored.
 * @param[in] s Pointer to bytes (may contain non-printables; no NUL required).
 * @param[in] len Number of bytes from @p s to copy.
 * @sa editorDelRow(), editorInsertNewline(), editorRowAppendString()
 *
 * Shifts rows after @p at, initializes the new row's fields, and updates
 * indexes and dirty state. Copies exactly @p len bytes from @p s and appends a
 * NUL terminator.
 *
 * Ownership: @p s is not owned and is not modified. The new row holds its own
 * NUL-terminated copy.
 *
 * @param[in] at Destination index in [0, E.numrows]. Out-of-range is ignored.
 * @param[in] s Pointer to bytes (may contain non-printables; no NUL required).
 * @param[in] len Number of bytes from @p s to copy.
 * @sa editorDelRow(), editorInsertNewline(), editorRowAppendString()
 */
void editorInsertRow(struct editorBuffer *b, int at, char *s, size_t len) {
  if (at < 0 || at > b->numrows) {
    return;
  }
  b->row = realloc(b->row, sizeof(erow) * (b->numrows + 1));
  memmove(&b->row[at + 1], &b->row[at], sizeof(erow) * (b->numrows - at));
  for (int j = at + 1; j <= b->numrows; j++) {
    b->row[j].idx++;
  }
  b->row[at].idx = at;
  b->row[at].size = (int)len;
  b->row[at].chars = malloc(len + 1);
  memcpy(b->row[at].chars, s, len);
  b->row[at].chars[len] = '\0';
  b->row[at].rsize = 0;
  b->row[at].render = NULL;
  b->row[at].hl = NULL;
  /* Compare the new row's outgoing state with what its successor used to see. */
  b->row[at].hl_open_comment = at > 0 && b->row[at - 1].hl_open_comment;
  b->row[at].kind = ROW_KIND_NORMAL;
  b->numrows++;
  editorUpdateRow(b, &b->row[at]);
  b->dirty++;
}

/**
 * @brief Free dynamic memory associated with a row.
 * @ingroup row
 */
void editorFreeRow(erow *row) {
  free(row->render);
  free(row->chars);
  free(row->hl);
}

/**
 * @brief Delete row at index `at`.
 * @ingroup row
 */
void editorDelRow(struct editorBuffer *b, int at) {
  if (at < 0 || at >= b->numrows) {
    return;
  }
  editorFreeRow(&b->row[at]);
  memmove(&b->row[at], &b->row[at + 1], sizeof(erow) * (b->numrows - at - 1));
  for (int j = at; j < b->numrows - 1; j++) {
    b->row[j].idx--;
  }
  b->numrows--;
  if (at < b->numrows) {
    editorUpdateSyntax(b, &b->row[at]);
  }
  b->dirty++;
}

/**
 * @brief Insert a character into a row at index `at`.
 * @ingroup row
 */
void editorRowInsertChar(struct editorBuffer *b, erow *row, int at, int c) {
  if (at < 0 || at > row->size) {
    at = row->size;
  }
  row->chars = realloc(row->chars, row->size + 2);
  memmove(&row->chars[at + 1], &row->chars[at], row->size - at + 1);
  row->size++;
  row->chars[at] = (char)c;
  editorUpdateRow(b, row);
  b->dirty++;
}

/**
 * @brief Append a byte sequence to the end of a row.
 * @ingroup row
 */
void editorRowAppendString(struct editorBuffer *b, erow *row, char *s, size_t len) {
  row->chars = realloc(row->chars, row->size + len + 1);
  memcpy(&row->chars[row->size], s, len);
  row->size += (int)len;
  row->chars[row->size] = '\0';
  editorUpdateRow(b, row);
  b->dirty++;
}

/**
 * @brief Delete a character at index `at` in a row.
 * @ingroup row
 */
void editorRowDelChar(struct editorBuffer *b, erow *row, int at) {
  if (at < 0 || at >= row->size) {
    return;
  }
  memmove(&row->chars[at], &row->chars[at + 1], row->size - at);
  row->size--;
  editorUpdateRow(b, row);
  b->dirty++;
}

/**
 * @brief Truncate a row at column `at` (delete from cursor to end of line).
 * @ingroup row
 */
void editorDelRowAtChar(struct editorBuffer *b, erow *row, int at) {
  if (at < 0 || at >= row->size) {
    return;
  }
  row->size = at;
  row->chars[row->size] = '\0';
  editorUpdateRow(b, row);
  b->dirty++;
}

