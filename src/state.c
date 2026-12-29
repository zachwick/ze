/**
 * @file state.c
 * @brief Implementation of multi-buffer and split-window layout.
 * @ingroup state
 */
#include <stdlib.h>
#include <string.h>

#include "ze.h"
#include "row.h"
#include "state.h"
#include "syntax.h"
#include "plugins.h"

/** Global editor configuration (buffers, windows, terminal). */
struct editorConfig E;

/**
 * @brief Resolve the buffer for the focused window, or buffer 0 if invalid.
 */
struct editorBuffer *editor_current_buffer(void) {
  if (E.nwindows <= 0 || E.focus < 0 || E.focus >= E.nwindows) {
    return &E.buffers[0];
  }
  int bi = E.windows[E.focus].buffer_idx;
  if (bi < 0 || bi >= E.buffer_count) {
    return &E.buffers[0];
  }
  return &E.buffers[bi];
}

/**
 * @brief Pointer to the focused window entry (undefined if @c nwindows is 0).
 */
struct editorWindow *editor_focused_window(void) {
  return &E.windows[E.focus];
}

void editor_buffer_init(struct editorBuffer *b) {
  memset(b, 0, sizeof(*b));
}

void editor_buffer_clear(struct editorBuffer *b) {
  if (b == NULL) {
    return;
  }
  while (b->numrows > 0) {
    editorDelRow(b, b->numrows - 1);
  }
  if (b->filename) {
    free(b->filename);
    b->filename = NULL;
  }
  free(b->row);
  b->row = NULL;
  b->syntax = NULL;
  b->cx = 0;
  b->cy = 0;
  b->rx = 0;
  b->rowoff = 0;
  b->coloff = 0;
  b->dirty = 0;
}

void editor_layout_recompute(void) {
  if (E.term_rows < 3 || E.term_cols < 1) {
    return;
  }
  E.screenrows = E.term_rows - 2;
  E.screencols = E.term_cols;

  if (E.nwindows <= 1) {
    E.windows[0].buffer_idx = 0;
    E.windows[0].row0 = 0;
    E.windows[0].col0 = 0;
    E.windows[0].screenrows = E.screenrows;
    E.windows[0].screencols = E.screencols;
    return;
  }

  if (E.split_axis == ZE_SPLIT_VERTICAL) {
    const int sep_cols = 1;
    int inner = E.screencols - sep_cols;
    if (inner < 2) {
      inner = 1;
    }
    int w1 = inner / 2;
    int w2 = inner - w1;
    E.windows[0].row0 = 0;
    E.windows[0].col0 = 0;
    E.windows[0].screenrows = E.screenrows;
    E.windows[0].screencols = w1;
    E.windows[1].row0 = 0;
    E.windows[1].col0 = w1 + sep_cols;
    E.windows[1].screenrows = E.screenrows;
    E.windows[1].screencols = w2;
  } else if (E.split_axis == ZE_SPLIT_HORIZONTAL) {
    /* Need at least 3 content rows to show two panes plus a separator line. */
    const int sep_rows = (E.screenrows >= 3) ? 1 : 0;
    int inner = E.screenrows - sep_rows;
    if (inner < 1) {
      inner = 1;
    }
    int h1 = inner / 2;
    int h2 = inner - h1;
    E.windows[0].row0 = 0;
    E.windows[0].col0 = 0;
    E.windows[0].screenrows = h1;
    E.windows[0].screencols = E.screencols;
    E.windows[1].row0 = h1 + sep_rows;
    E.windows[1].col0 = 0;
    E.windows[1].screenrows = h2;
    E.windows[1].screencols = E.screencols;
  }
}

void editor_split_vertical(void) {
  if (E.nwindows >= 2) {
    return;
  }
  editor_buffer_init(&E.buffers[1]);
  E.buffer_count = 2;
  E.split_axis = ZE_SPLIT_VERTICAL;
  E.windows[0].buffer_idx = 0;
  E.windows[1].buffer_idx = 1;
  E.nwindows = 2;
  E.focus = 1;
  editor_layout_recompute();
}

void editor_split_horizontal(void) {
  if (E.nwindows >= 2) {
    return;
  }
  editor_buffer_init(&E.buffers[1]);
  E.buffer_count = 2;
  E.split_axis = ZE_SPLIT_HORIZONTAL;
  E.windows[0].buffer_idx = 0;
  E.windows[1].buffer_idx = 1;
  E.nwindows = 2;
  E.focus = 1;
  editor_layout_recompute();
}

void editor_next_window(void) {
  if (E.nwindows <= 1) {
    return;
  }
  E.focus = (E.focus + 1) % E.nwindows;
}

void editor_prev_window(void) {
  if (E.nwindows <= 1) {
    return;
  }
  E.focus = (E.focus + E.nwindows - 1) % E.nwindows;
}

int editor_any_buffer_dirty(void) {
  for (int i = 0; i < E.buffer_count; i++) {
    if (E.buffers[i].dirty) {
      return 1;
    }
  }
  return 0;
}

/**
 * @brief Remove the focused pane when split if its buffer is clean; keep the other buffer full-screen.
 *
 * After unsplit, the surviving document always lives in @c buffers[0] so a later
 * split (which reinitializes @c buffers[1]) cannot discard it.
 */
int editor_try_close_window(void) {
  if (E.nwindows <= 1) {
    return 1;
  }
  int close_idx = E.windows[E.focus].buffer_idx;
  int survivor_idx = E.windows[1 - E.focus].buffer_idx;
  if (E.buffers[close_idx].dirty) {
    return 2;
  }
  editor_buffer_clear(&E.buffers[close_idx]);
  if (survivor_idx != 0) {
    E.buffers[0] = E.buffers[survivor_idx];
    editor_buffer_init(&E.buffers[survivor_idx]);
  }
  E.nwindows = 1;
  E.focus = 0;
  E.split_axis = ZE_SPLIT_NONE;
  E.windows[0].buffer_idx = 0;
  E.buffer_count = 1;
  editor_layout_recompute();
  return 0;
}

void editor_shutdown(void) {
  for (int i = 0; i < ZE_MAX_BUFFERS; i++) {
    editor_buffer_clear(&E.buffers[i]);
  }
  E.buffer_count = 0;
  E.nwindows = 0;
  editorSyntaxShutdown();
  pluginsFreeSyntaxIndex();
}
