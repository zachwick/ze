/**
 * @file render.c
 * @brief Multi-pane draw, status/message bars, and focused cursor placement.
 * @ingroup render
 */
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "ze.h"
#include "row.h"
#include "buffer.h"
#include "theme.h"
#include "status.h"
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
 * Emit the SGR sequence for a theme palette index into @p buf.
 * @param background Non-zero to emit a background color, otherwise foreground.
 * @return Number of bytes written.
 */
static int format_theme_sgr(char *buf, size_t buflen, int color, int background) {
  if (color == THEME_COLOR_DEFAULT) {
    return snprintf(buf, buflen, background ? "\x1b[49m" : "\x1b[39m");
  }
  if (color >= 0 && color <= 7) {
    return snprintf(buf, buflen, "\x1b[%dm", (background ? 40 : 30) + color);
  }
  if (color >= 8 && color <= 15) {
    return snprintf(buf, buflen, "\x1b[%dm", (background ? 100 : 90) + (color - 8));
  }
  return snprintf(buf, buflen, background ? "\x1b[48;5;%dm" : "\x1b[38;5;%dm", color);
}

static void ab_append_theme_color(struct abuf *ab, int color, int background) {
  char buf[16];
  int len = format_theme_sgr(buf, sizeof(buf), color, background);
  if (len > 0) {
    abAppend(ab, buf, len);
  }
}

/** Apply the active theme background and normal foreground. */
static void ab_apply_theme_base(struct abuf *ab) {
  ab_append_theme_color(ab, editorThemeBackground(), 1);
  ab_append_theme_color(ab, editorThemeColor(HL_NORMAL), 0);
}

/** Reset attributes, then restore the active theme background and normal text. */
static void ab_reset_theme(struct abuf *ab) {
  abAppend(ab, "\x1b[m", 3);
  ab_apply_theme_base(ab);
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
    const char *welcome = editorWelcomeMessage();
    if (welcome != NULL && welcome[0] != '\0' && pane_y == pane_height / 3) {
      int welcomelen = (int)strlen(welcome);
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
  int current_color = editorThemeColor(HL_NORMAL);
  int j;
  for (j = 0; j < len; j++) {
    if (iscntrl(c[j])) {
      char sym = (c[j] <= 26) ? '@' + c[j] : '?';
      abAppend(ab, "\x1b[7m", 4);
      abAppend(ab, &sym, 1);
      ab_reset_theme(ab);
      if (current_color != editorThemeColor(HL_NORMAL)) {
        ab_append_theme_color(ab, current_color, 0);
      }
    } else {
      int color = editorThemeColor(hl[j]);
      if (color != current_color) {
        current_color = color;
        ab_append_theme_color(ab, color, 0);
      }
      abAppend(ab, &c[j], 1);
    }
  }
  ab_append_theme_color(ab, editorThemeColor(HL_NORMAL), 0);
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
  ab_reset_theme(ab);
}

/** Dim horizontal rule across the full content width. */
static void append_horizontal_split_rule(struct abuf *ab) {
  abAppend(ab, "\x1b[90m", 5);
  abAppend(ab, "\x1b[7m", 4);
  for (int c = 0; c < E.screencols; c++) {
    abAppend(ab, "-", 1);
  }
  ab_reset_theme(ab);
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
  ab_apply_theme_base(ab);
  abAppend(ab, "\x1b[7m", 4);
  char *status = NULL;
  char *rstatus = NULL;
  editorStatusBarText(&status, &rstatus);
  const char *left = status != NULL ? status : "";
  const char *right = rstatus != NULL ? rstatus : "";
  int len = (int)strlen(left);
  int rlen = (int)strlen(right);
  if (len > E.screencols) len = E.screencols;
  if (rlen > E.screencols) rlen = E.screencols;
  abAppend(ab, left, len);
  while (len < E.screencols) {
    if (E.screencols - len == rlen) {
      abAppend(ab, right, rlen);
      break;
    } else {
      abAppend(ab, " ", 1);
      len++;
    }
  }
  free(status);
  free(rstatus);
  ab_reset_theme(ab);
  abAppend(ab, "\r\n", 2);
}

void editorDrawMessageBar(struct abuf *ab) {
  ab_apply_theme_base(ab);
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
  ab_apply_theme_base(&ab);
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
  abAppend(&ab, "\x1b[0m", 4);
  write(STDOUT_FILENO, ab.b, ab.len);
  abFree(&ab);
}
