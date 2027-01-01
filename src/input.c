/**
 * @file input.c
 * @brief Prompt loop, cursor motion, and key dispatch.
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
      editorSetStatusMessage("");
      if (callback) { callback(buf, c); }
      return buf;
    } else if (!iscntrl((unsigned char)c) && (unsigned char)c < 128) {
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

void editorMoveHome(void) {
  editor_current_buffer()->cx = 0;
}

void editorMoveEnd(void) {
  struct editorBuffer *b = editor_current_buffer();
  if (b->cy < b->numrows) {
    b->cx = b->row[b->cy].size;
  }
}

static void editorPageMove(char key) {
  struct editorBuffer *b = editor_current_buffer();
  struct editorWindow *w = editor_focused_window();
  if (key == PAGE_UP) {
    b->cy = b->rowoff;
  } else {
    b->cy = b->rowoff + w->screenrows - 1;
    if (b->cy > b->numrows) {
      b->cy = b->numrows;
    }
  }
  int times = w->screenrows;
  while (times--) {
    editorMoveCursor(key == PAGE_UP ? ARROW_UP : ARROW_DOWN);
  }
}

void editorPageUp(void) {
  editorPageMove(PAGE_UP);
}

void editorPageDown(void) {
  editorPageMove(PAGE_DOWN);
}

void editorDeleteCurrentLine(void) {
  struct editorBuffer *b = editor_current_buffer();
  editorDelRow(b, b->cy);
}

void editorDeleteToEol(void) {
  struct editorBuffer *b = editor_current_buffer();
  if (b->cy < b->numrows) {
    editorDelRowAtChar(b, &b->row[b->cy], b->cx);
  }
}

static int quit_times = ZE_QUIT_TIMES;

void editorResetQuitConfirm(void) {
  quit_times = ZE_QUIT_TIMES;
}

void editorRequestQuit(void) {
  if (editor_any_buffer_dirty() && quit_times > 0) {
    editorSetStatusMessage("WARNING!! A buffer has unsaved changes. Press C-q %d more time to quit.", quit_times);
    quit_times--;
    return;
  }
  write(STDOUT_FILENO, "\x1b[0m", 4);
  write(STDOUT_FILENO, "\x1b[2J", 4);
  write(STDOUT_FILENO, "\x1b[H", 3);
  editor_quit();
  exit(0);
}

static int editorReadonlyBlocksKey(char c) {
  switch (c) {
  case '\r':
  case CTRL_KEY('t'):
  case CTRL_KEY('i'):
  case CTRL_KEY('d'):
  case CTRL_KEY('k'):
  case BACKSPACE:
  case CTRL_KEY('h'):
    return 1;
  default:
    return !iscntrl((unsigned char)c);
  }
}

void editorProcessKeypress(void) {
  char c = editorReadKey();
  unsigned char code = (unsigned char)c;
  struct editorBuffer *b = editor_current_buffer();

  if (pluginsHandleDirectoryKey(code)) {
    if (code != CTRL_KEY('q')) {
      editorResetQuitConfirm();
    }
    return;
  }
  if (pluginsHandleReplKey(code)) {
    if (code != CTRL_KEY('q')) {
      editorResetQuitConfirm();
    }
    return;
  }
  if (b->readonly && editorReadonlyBlocksKey(c)) {
    editorSetStatusMessage("Directory listing is read-only");
    editorResetQuitConfirm();
    return;
  }
  if (pluginsHandleGlobalKey(code)) {
    if (code != CTRL_KEY('q')) {
      editorResetQuitConfirm();
    }
    return;
  }
  if (c == '\t' || (!iscntrl(code) && code < 128)) {
    editor_repl_ensure_input_cursor();
    editorInsertChar(c);
  }
  if (code != CTRL_KEY('q')) {
    editorResetQuitConfirm();
  }
}
