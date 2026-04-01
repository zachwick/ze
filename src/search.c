/**
 * @file search.c
 * @brief Interactive forward search on the focused buffer (incremental prompt).
 * @ingroup search
 */
#include <stdlib.h>
#include <string.h>

#include "ze.h"
#include "row.h"
#include "input.h"
#include "state.h"

/**
 * @brief Highlight matches and move cursor during interactive search.
 * @ingroup search
 */
void editorFindCallback(char *query, int key) {
  static int last_match = -1;
  static int direction = 1;

  static int saved_hl_line;
  static char *saved_hl = NULL;

  struct editorBuffer *b = editor_current_buffer();

  if (saved_hl) {
    memcpy(b->row[saved_hl_line].hl, saved_hl, b->row[saved_hl_line].rsize);
    free(saved_hl);
    saved_hl = NULL;
  }

  if (key == '\r' || key == '\x1b') {
    last_match = -1;
    direction = 1;
    return;
  } else if (key == ARROW_RIGHT || key == ARROW_DOWN) {
    direction = 1;
  } else if (key == ARROW_LEFT || key == ARROW_UP) {
    direction = -1;
  } else {
    last_match = -1;
    direction = 1;
  }

  if (last_match == -1) {
    direction = 1;
  }
  int current = last_match;
  for (int i = 0; i < b->numrows; i++) {
    current += direction;
    if (current == -1) {
      current = b->numrows - 1;
    } else if (current == b->numrows) {
      current = 0;
    }
    erow *row = &b->row[current];
    if (!row->render) editorUpdateRow(b, row);
    char *match = strstr(row->render, query);
    if (match) {
      last_match = current;
      b->cy = current;
      b->cx = editorRowRxToCx(row, (int)(match - row->render));
      b->rowoff = b->numrows;

      saved_hl_line = current;
      saved_hl = malloc(row->rsize);
      memcpy(saved_hl, row->hl, row->rsize);
      memset(&row->hl[match - row->render], HL_MATCH, strlen(query));
      break;
    }
  }
}

/**
 * @brief Prompt for a query and perform an interactive forward search.
 * @ingroup search
 */
void editorFind(void) {
  struct editorBuffer *b = editor_current_buffer();
  int saved_cx = b->cx;
  int saved_cy = b->cy;
  int saved_coloff = b->coloff;
  int saved_rowoff = b->rowoff;
  char *query = editorPrompt("Search: %s", editorFindCallback);
  if (query) {
    free(query);
  } else {
    b->cx = saved_cx;
    b->cy = saved_cy;
    b->coloff = saved_coloff;
    b->rowoff = saved_rowoff;
  }
}
