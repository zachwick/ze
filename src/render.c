/**
 * @file render.c
 * @brief Multi-pane draw, status/message bars, and focused cursor placement.
 * @ingroup render
 */
#include <ctype.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

#include "ze.h"
#include "row.h"
#include "buffer.h"
#include "syntax.h"
#include "state.h"

/**
 * @brief Recompute scroll offsets for the focused buffer and pane.
 * @ingroup render
 */
void editorScroll(void) {
  struct editorBuffer *b = editor_current_buffer();
  struct editorWindow *w = editor_focused_window();
  b->rx = 0;
  if (b->cy < b->numrows) {
    b->rx = editorRowCxToRx(&b->row[b->cy], b->cx);
  }
  if (b->cy < b->rowoff) {
    b->rowoff = b->cy;
  }
  if (b->cy >= b->rowoff + w->screenrows) {
    b->rowoff = b->cy - w->screenrows + 1;
  }
  if (b->rx < b->coloff) {
    b->coloff = b->rx;
  }
  if (b->rx >= b->coloff + w->screencols) {
    b->coloff = b->rx - w->screencols + 1;
  }
}

/**
 * Append up to maxcols visible columns of one logical buffer line (syntax highlighting).
 * @return Number of terminal columns consumed (0..maxcols).
 */
static int append_line_slice(struct abuf *ab, struct editorBuffer *buf, int filerow, int coloff, int maxcols,
                             int pane_y, int pane_height) {
  if (maxcols <= 0) {
    return 0;
  }
  if (buf->numrows == 0) {
    if (pane_y == pane_height / 3) {
      char welcome[80];
      int welcomelen = snprintf(welcome, sizeof(welcome), "ze -- version %s", ZE_VERSION);
      if (welcomelen > maxcols) {
        welcomelen = maxcols;
      }
      int padding = (maxcols - welcomelen) / 2;
      int cols = 0;
      if (padding) {
        abAppend(ab, "~", 1);
        padding--;
        cols++;
      }
      while (padding-- > 0) {
        abAppend(ab, " ", 1);
        cols++;
      }
      abAppend(ab, welcome, welcomelen);
      cols += welcomelen;
      return cols > maxcols ? maxcols : cols;
    }
    abAppend(ab, "~", 1);
    return 1;
  }
  if (filerow >= buf->numrows) {
    abAppend(ab, "~", 1);
    return 1;
  }
  int len = buf->row[filerow].rsize - coloff;
  if (len < 0) len = 0;
  if (len > maxcols) len = maxcols;
  char *c = &buf->row[filerow].render[coloff];
  unsigned char *hl = &buf->row[filerow].hl[coloff];
  int current_color = -1;
  int j;
  for (j = 0; j < len; j++) {
    if (iscntrl(c[j])) {
      char sym = (c[j] <= 26) ? '@' + c[j] : '?';
      abAppend(ab, "\x1b[7m", 4);
      abAppend(ab, &sym, 1);
      abAppend(ab, "\x1b[m", 3);
      if (current_color != -1) {
        char bufcol[16];
        int clen = snprintf(bufcol, sizeof(bufcol), "\x1b[%dm", current_color);
        abAppend(ab, bufcol, clen);
      }
    } else if (hl[j] == HL_NORMAL) {
      if (current_color != -1) {
        abAppend(ab, "\x1b[39m", 5);
        current_color = -1;
      }
      abAppend(ab, &c[j], 1);
    } else {
      int color = editorSyntaxToColor(hl[j]);
      if (color != current_color) {
        current_color = color;
        char bufcol[16];
        int clen = snprintf(bufcol, sizeof(bufcol), "\x1b[%dm", color);
        abAppend(ab, bufcol, clen);
      }
      abAppend(ab, &c[j], 1);
    }
  }
  abAppend(ab, "\x1b[39m", 5);
  return j;
}

/**
 * @param clear_eol If non-zero, clear from cursor to end of line after padding (use for last pane on a row).
 */
static void draw_pane_line(struct abuf *ab, struct editorBuffer *buf, struct editorWindow *w, int pane_y,
                          int clear_eol) {
  int filerow = pane_y + buf->rowoff;
  int n = append_line_slice(ab, buf, filerow, buf->coloff, w->screencols, pane_y, w->screenrows);
  while (n < w->screencols) {
    abAppend(ab, " ", 1);
    n++;
  }
  if (clear_eol) {
    abAppend(ab, "\x1b[K", 3);
  }
}

/** Dim vertical rule between side-by-side panes (single column). */
static void append_vertical_split_rule(struct abuf *ab) {
  abAppend(ab, "\x1b[90m", 5);
  abAppend(ab, "\x1b[7m", 4);
  abAppend(ab, "|", 1);
  abAppend(ab, "\x1b[m", 3);
}

/** Dim horizontal rule across the full content width. */
static void append_horizontal_split_rule(struct abuf *ab) {
  abAppend(ab, "\x1b[90m", 5);
  abAppend(ab, "\x1b[7m", 4);
  for (int c = 0; c < E.screencols; c++) {
    abAppend(ab, "-", 1);
  }
  abAppend(ab, "\x1b[m", 3);
}

void editorDrawRows(struct abuf *ab) {
  if (E.nwindows <= 1) {
    struct editorBuffer *buf = &E.buffers[E.windows[0].buffer_idx];
    struct editorWindow *w = &E.windows[0];
    for (int y = 0; y < w->screenrows; y++) {
      draw_pane_line(ab, buf, w, y, 1);
      abAppend(ab, "\r\n", 2);
    }
    return;
  }

  if (E.split_axis == ZE_SPLIT_VERTICAL) {
    struct editorBuffer *b0 = &E.buffers[E.windows[0].buffer_idx];
    struct editorBuffer *b1 = &E.buffers[E.windows[1].buffer_idx];
    struct editorWindow *w0 = &E.windows[0];
    struct editorWindow *w1 = &E.windows[1];
    for (int y = 0; y < E.screenrows; y++) {
      draw_pane_line(ab, b0, w0, y, 0);
      append_vertical_split_rule(ab);
      draw_pane_line(ab, b1, w1, y, 1);
      abAppend(ab, "\r\n", 2);
    }
    return;
  }

  if (E.split_axis == ZE_SPLIT_HORIZONTAL) {
    struct editorWindow *w0 = &E.windows[0];
    struct editorWindow *w1 = &E.windows[1];
    struct editorBuffer *buf0 = &E.buffers[w0->buffer_idx];
    struct editorBuffer *buf1 = &E.buffers[w1->buffer_idx];
    for (int y = 0; y < w0->screenrows; y++) {
      draw_pane_line(ab, buf0, w0, y, 1);
      abAppend(ab, "\r\n", 2);
    }
    append_horizontal_split_rule(ab);
    abAppend(ab, "\r\n", 2);
    for (int y = 0; y < w1->screenrows; y++) {
      draw_pane_line(ab, buf1, w1, y, 1);
      abAppend(ab, "\r\n", 2);
    }
  }
}

void editorDrawStatusBar(struct abuf *ab) {
  struct editorBuffer *b = editor_current_buffer();
  abAppend(ab, "\x1b[7m", 4);
  char status[80], rstatus[80];
  int len = snprintf(status, sizeof(status), "%.20s - %d lines %s",
                       b->filename ? b->filename : "[No Name]", b->numrows,
                       b->dirty ? "(modified)" : "");
  int rlen = snprintf(rstatus, sizeof(rstatus), "%s | %d/%d",
                      b->syntax ? b->syntax->filetype : "no ft", b->cy + 1, b->numrows);
  if (len > E.screencols) len = E.screencols;
  abAppend(ab, status, len);
  while (len < E.screencols) {
    if (E.screencols - len == rlen) {
      abAppend(ab, rstatus, rlen);
      break;
    } else {
      abAppend(ab, " ", 1);
      len++;
    }
  }
  abAppend(ab, "\x1b[m", 3);
  abAppend(ab, "\r\n", 2);
}

void editorDrawMessageBar(struct abuf *ab) {
  abAppend(ab, "\x1b[K", 3);
  int msglen = (int)strlen(E.statusmsg);
  if (msglen > E.screencols) msglen = E.screencols;
  if (msglen && time(NULL) - E.statusmsg_time < 1) {
    abAppend(ab, E.statusmsg, msglen);
  }
}

void editorRefreshScreen(void) {
  editorScroll();
  struct abuf ab = ABUF_INIT;
  abAppend(&ab, "\x1b[?25l", 6);
  abAppend(&ab, "\x1b[H", 3);
  editorDrawRows(&ab);
  editorDrawStatusBar(&ab);
  editorDrawMessageBar(&ab);
  struct editorBuffer *b = editor_current_buffer();
  struct editorWindow *w = editor_focused_window();
  int pane_y = b->cy - b->rowoff;
  if (pane_y < 0) pane_y = 0;
  if (pane_y >= w->screenrows) pane_y = w->screenrows - 1;
  int screen_row = w->row0 + pane_y + 1;
  int screen_col = w->col0 + (b->rx - b->coloff) + 1;
  if (screen_row < 1) screen_row = 1;
  if (screen_col < 1) screen_col = 1;
  char buf[32];
  snprintf(buf, sizeof(buf), "\x1b[%d;%dH", screen_row, screen_col);
  abAppend(&ab, buf, strlen(buf));
  abAppend(&ab, "\x1b[?25h", 6);
  write(STDOUT_FILENO, ab.b, ab.len);
  abFree(&ab);
}
