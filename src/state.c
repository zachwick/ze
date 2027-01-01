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
#include "theme.h"
#include "status.h"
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
  b->directory = 0;
  b->readonly = 0;
  b->repl = 0;
  b->repl_input_row = 0;
  b->repl_input_col = 0;
  b->repl_cont_col = ZE_REPL_CONT_COL;
}

void editor_layout_recompute(void) {
  if (E.term_rows < 3 || E.term_cols < 1) {
    return;
  }
  E.screenrows = E.term_rows - 2;
  E.screencols = E.term_cols;

  if (E.nwindows <= 1) {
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

static void editor_split(zeSplitAxis axis) {
  if (E.nwindows >= 2) {
    return;
  }
  int shown = E.windows[E.focus].buffer_idx;
  E.split_axis = axis;
  E.windows[1].buffer_idx = shown;
  E.nwindows = 2;
  E.focus = 1;
  editor_layout_recompute();
}

void editor_split_vertical(void) {
  editor_split(ZE_SPLIT_VERTICAL);
}

void editor_split_horizontal(void) {
  editor_split(ZE_SPLIT_HORIZONTAL);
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

void editor_next_buffer(void) {
  if (E.buffer_count <= 1 || E.nwindows <= 0) {
    return;
  }
  struct editorWindow *w = editor_focused_window();
  w->buffer_idx = (w->buffer_idx + 1) % E.buffer_count;
}

void editor_prev_buffer(void) {
  if (E.buffer_count <= 1 || E.nwindows <= 0) {
    return;
  }
  struct editorWindow *w = editor_focused_window();
  w->buffer_idx = (w->buffer_idx + E.buffer_count - 1) % E.buffer_count;
}

int editor_find_buffer_by_filename(const char *filename) {
  if (filename == NULL) {
    return -1;
  }
  for (int i = 0; i < E.buffer_count; i++) {
    if (E.buffers[i].filename != NULL && strcmp(E.buffers[i].filename, filename) == 0) {
      return i;
    }
  }
  return -1;
}

int editor_find_repl_buffer(void) {
  for (int i = 0; i < E.buffer_count; i++) {
    if (E.buffers[i].repl) {
      return i;
    }
  }
  return -1;
}

/**
 * @brief Keep the remembered REPL source index valid after a buffer is removed.
 */
static void editor_adjust_repl_source_after_close(int closed_idx) {
  if (E.repl_source_idx == closed_idx) {
    E.repl_source_idx = -1;
  } else if (E.repl_source_idx > closed_idx) {
    E.repl_source_idx--;
  }
}

int editor_focused_buffer_is_unused(void) {
  struct editorBuffer *b = editor_current_buffer();
  return b->filename == NULL && b->numrows == 0 && b->dirty == 0;
}

void editor_buffer_mark_dirty(struct editorBuffer *b) {
  if (b != NULL && !b->repl) {
    b->dirty++;
  }
}

int editor_repl_cursor_in_input(struct editorBuffer *b) {
  int cont_col;
  if (b == NULL || !b->repl) {
    return 1;
  }
  if (b->cy > b->repl_input_row) {
    cont_col = b->repl_cont_col > 0 ? b->repl_cont_col : ZE_REPL_CONT_COL;
    return b->cx >= cont_col;
  }
  return b->cy == b->repl_input_row && b->cx >= b->repl_input_col;
}

void editor_repl_ensure_input_cursor(void) {
  struct editorBuffer *b = editor_current_buffer();
  int cont_col;
  int line_size;
  if (!b->repl || editor_repl_cursor_in_input(b)) {
    return;
  }
  if (b->cy > b->repl_input_row && b->cy < b->numrows) {
    cont_col = b->repl_cont_col > 0 ? b->repl_cont_col : ZE_REPL_CONT_COL;
    line_size = b->row[b->cy].size;
    b->cx = cont_col < line_size ? cont_col : line_size;
    return;
  }
  if (b->numrows <= 0) {
    b->cy = 0;
    b->cx = 0;
    return;
  }
  b->cy = b->numrows - 1;
  b->cx = b->row[b->cy].size;
}

int editor_window_showing_buffer(int buffer_idx) {
  for (int i = 0; i < E.nwindows; i++) {
    if (E.windows[i].buffer_idx == buffer_idx) {
      return i;
    }
  }
  return -1;
}

int editor_add_buffer(void) {
  if (E.buffer_count >= ZE_MAX_BUFFERS) {
    return -1;
  }
  int idx = E.buffer_count;
  editor_buffer_init(&E.buffers[idx]);
  E.buffer_count++;
  return idx;
}

void editor_discard_last_buffer(void) {
  if (E.buffer_count <= 1) {
    return;
  }
  E.buffer_count--;
  editor_adjust_repl_source_after_close(E.buffer_count);
  editor_buffer_clear(&E.buffers[E.buffer_count]);
}

int editor_close_buffer(void) {
  if (E.nwindows <= 0 || E.buffer_count <= 0) {
    return 1;
  }
  struct editorWindow *focused = editor_focused_window();
  int idx = focused->buffer_idx;
  if (idx < 0 || idx >= E.buffer_count) {
    return 1;
  }
  if (E.buffers[idx].dirty) {
    return 1;
  }
  if (E.buffer_count == 1) {
    editor_buffer_clear(&E.buffers[0]);
    focused->buffer_idx = 0;
    editor_adjust_repl_source_after_close(0);
    return 0;
  }

  int prev = (idx + E.buffer_count - 1) % E.buffer_count;
  editor_buffer_clear(&E.buffers[idx]);
  if (idx < E.buffer_count - 1) {
    memmove(&E.buffers[idx], &E.buffers[idx + 1],
            sizeof(struct editorBuffer) * (size_t)(E.buffer_count - idx - 1));
  }
  E.buffer_count--;
  editor_buffer_init(&E.buffers[E.buffer_count]);
  editor_adjust_repl_source_after_close(idx);

  int shown_prev = (idx == 0) ? E.buffer_count - 1 : prev;
  for (int i = 0; i < E.nwindows; i++) {
    if (E.windows[i].buffer_idx == idx) {
      E.windows[i].buffer_idx = shown_prev;
    } else if (E.windows[i].buffer_idx > idx) {
      E.windows[i].buffer_idx--;
    }
  }
  return 0;
}

void editor_show_buffer(int buffer_idx) {
  if (buffer_idx < 0 || buffer_idx >= E.buffer_count || E.nwindows <= 0) {
    return;
  }
  editor_focused_window()->buffer_idx = buffer_idx;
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
 * @brief Remove the focused pane when split. Open buffers stay loaded.
 */
int editor_try_close_window(void) {
  if (E.nwindows <= 1) {
    return 1;
  }
  int survivor_buf = E.windows[1 - E.focus].buffer_idx;
  E.nwindows = 1;
  E.focus = 0;
  E.split_axis = ZE_SPLIT_NONE;
  E.windows[0].buffer_idx = survivor_buf;
  editor_layout_recompute();
  return 0;
}

void editor_shutdown(void) {
  for (int i = 0; i < E.buffer_count; i++) {
    editor_buffer_clear(&E.buffers[i]);
  }
  E.buffer_count = 0;
  E.nwindows = 0;
  editorSyntaxShutdown();
  editorThemeShutdown();
  editorStatusShutdown();
  pluginsFreeSyntaxIndex();
}
