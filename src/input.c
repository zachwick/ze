/**
 * @file input.c
 * @brief Prompt loop, cursor motion, and default keymap (including split/focus keys).
 * @ingroup input
 */
#include <ctype.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "ze.h"
#include "status.h"
#include "terminal.h"
#include "render.h"
#include "edit.h"
#include "fileio.h"
#include "search.h"
#include "row.h"
#include "plugins.h"
#include "state.h"
#include "init.h"

extern struct editorConfig E;

char* editorPrompt(char *prompt, void (*callback)(char *, int)) {
  size_t bufsize = 128;
  char *buf = malloc(bufsize);
  size_t buflen = 0;
  buf[0] = '\0';
  while (1) {
    editorSetStatusMessage(prompt, buf);
    editorRefreshScreen();
    int c = editorReadKey();
    if (c == CTRL_KEY('h') || c == BACKSPACE) {
      if (buflen != 0) { buf[--buflen] = '\0'; }
    } else if (c == '\x1b') {
      editorSetStatusMessage("");
      if (callback) { callback(buf, c); }
      free(buf);
      return NULL;
    } else if (c == '\r') {
      if (buflen != 0) {
        editorSetStatusMessage("");
        if (callback) { callback(buf, c); }
        return buf;
      }
    } else if (!iscntrl(c) && c < 128) {
      if (buflen == bufsize - 1) {
        bufsize *= 2;
        buf = realloc(buf, bufsize);
      }
      buf[buflen++] = (char)c;
      buf[buflen] = '\0';
    }
    if (callback) { callback(buf, c); }
  }
}

void editorMoveCursor(char key) {
  struct editorBuffer *b = editor_current_buffer();
  erow *row = (b->cy >= b->numrows) ? NULL : &b->row[b->cy];
  switch (key) {
  case ARROW_LEFT:
    if (b->cx != 0) {
      b->cx--;
    } else if (b->cy > 0) {
      b->cy--;
      b->cx = b->row[b->cy].size;
    }
    break;
  case ARROW_RIGHT:
    if (row && b->cx < row->size) {
      b->cx++;
    } else if (row && b->cx == row->size) {
      b->cy++;
      b->cx = 0;
    }
    break;
  case ARROW_UP:
    if (b->cy != 0) { b->cy--; }
    break;
  case ARROW_DOWN:
    if (b->cy < b->numrows) { b->cy++; }
    break;
  }
  row = (b->cy >= b->numrows) ? NULL : &b->row[b->cy];
  int rowlen = row ? row->size : 0;
  if (b->cx > rowlen) { b->cx = rowlen; }
}

void editorProcessKeypress(void) {
  static int quit_times = ZE_QUIT_TIMES;
  char c = editorReadKey();
  if (pluginsHandleKey((unsigned char)c)) {
    quit_times = ZE_QUIT_TIMES;
    return;
  }
  struct editorBuffer *b = editor_current_buffer();
  struct editorWindow *w = editor_focused_window();
  switch (c) {
  case '\r':
    editorInsertNewline();
    break;
  case CTRL_KEY('q'):
    if (editor_any_buffer_dirty() && quit_times > 0) {
      editorSetStatusMessage("WARNING!! A buffer has unsaved changes. Press C-q %d more time to quit.", quit_times);
      quit_times--;
      return;
    }
    write(STDOUT_FILENO, "\x1b[2J", 4);
    write(STDOUT_FILENO, "\x1b[H", 3);
    editor_quit();
    exit(0);
    break;
  case CTRL_KEY('o'):
    editorOpen(NULL);
    break;
  case CTRL_KEY('t'):
    editorCloneTemplate();
    break;
  case CTRL_KEY('i'):
    editorInsertTimestamp();
    break;
  case CTRL_KEY('w'):
    editorSave();
    break;
  case CTRL_KEY('x'):
    editorExec();
    break;
  case HOME_KEY:
    b->cx = 0;
    break;
  case END_KEY:
    if (b->cy < b->numrows) { b->cx = b->row[b->cy].size; }
    break;
  case CTRL_KEY('s'):
    editorFind();
    break;
  case CTRL_KEY('d'):
    editorDelRow(b, b->cy);
    break;
  case CTRL_KEY('k'):
    editorDelRowAtChar(b, &b->row[b->cy], b->cx);
    break;
  case BACKSPACE:
  case CTRL_KEY('h'):
    editorDelChar();
    break;
  case PAGE_UP:
  case PAGE_DOWN: {
    if (c == PAGE_UP) { b->cy = b->rowoff; }
    else if (c == PAGE_DOWN) {
      b->cy = b->rowoff + w->screenrows - 1;
      if (b->cy > b->numrows) { b->cy = b->numrows; }
    }
    int times = w->screenrows;
    while (times--) { editorMoveCursor(c == PAGE_UP ? ARROW_UP : ARROW_DOWN); }
  } break;
  case ARROW_UP:
  case ARROW_DOWN:
  case ARROW_LEFT:
  case ARROW_RIGHT:
    editorMoveCursor(c);
    break;
  case CTRL_KEY('|'):
    editor_split_vertical();
    break;
  case CTRL_KEY('_'):
    editor_split_horizontal();
    break;
  case CTRL_KEY('u'):
    editor_next_window();
    break;
  case CTRL_KEY('y'):
    editor_prev_window();
    break;
  case CTRL_KEY('c'): {
    int r = editor_try_close_window();
    if (r == 2) {
      editorSetStatusMessage("Cannot close window: buffer has unsaved changes");
    }
  } break;
  case CTRL_KEY('l'):
  case '\x1b':
    break;
  default:
    editorInsertChar(c);
    break;
  }
  quit_times = ZE_QUIT_TIMES;
}
