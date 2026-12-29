/**
 * @file edit.c
 * @brief Implementation of insert/delete operations on editor_current_buffer().
 * @ingroup edit
 */
#include <time.h>
#include <string.h>

#include "ze.h"
#include "row.h"
#include "state.h"

/**
 * @brief Insert a character at the current cursor position.
 * @ingroup edit
 */
void editorInsertChar(int c) {
  struct editorBuffer *b = editor_current_buffer();
  if (b->cy == b->numrows) {
    editorInsertRow(b, b->numrows, "", 0);
  }
  editorRowInsertChar(b, &b->row[b->cy], b->cx, c);
  b->cx++;
}

/**
 * @brief Insert a formatted local timestamp string at the cursor.
 * @ingroup edit
 */
void editorInsertTimestamp(void) {
  time_t timer;
  char buffer[26];
  struct tm* tm_info;
  timer = time(NULL);
  tm_info = localtime(&timer);
  strftime(buffer, 26, "%Y-%m-%d %H:%M:%S", tm_info);
  int len = (int)strlen(buffer);
  for (int i = 0; i < len; i++) {
    editorInsertChar(buffer[i]);
  }
}

/**
 * @brief Insert a newline at the cursor position, splitting the line if needed.
 * @ingroup edit
 */
void editorInsertNewline(void) {
  struct editorBuffer *b = editor_current_buffer();
  if (b->cx == 0) {
    editorInsertRow(b, b->cy, "", 0);
  } else {
    erow *row = &b->row[b->cy];
    editorInsertRow(b, b->cy + 1, &row->chars[b->cx], row->size - b->cx);
    row = &b->row[b->cy];
    row->size = b->cx;
    row->chars[row->size] = '\0';
    editorUpdateRow(b, row);
  }
  b->cy++;
  b->cx = 0;
}

/**
 * @brief Delete the character left of the cursor or join with previous row.
 * @ingroup edit
 */
void editorDelChar(void) {
  struct editorBuffer *b = editor_current_buffer();
  if (b->cy == b->numrows) {
    return;
  }
  if (b->cx == 0 && b->cy == 0) {
    return;
  }
  erow *row = &b->row[b->cy];
  if (b->cx > 0) {
    editorRowDelChar(b, row, b->cx - 1);
    b->cx--;
  } else {
    b->cx = b->row[b->cy - 1].size;
    editorRowAppendString(b, &b->row[b->cy - 1], row->chars, row->size);
    editorDelRow(b, b->cy);
    b->cy--;
  }
}

