/**
 * @file ze.h
 * @brief Core editor types, macros, and global configuration.
 *
 * Editing state is split between @ref editorBuffer (document + cursor + scroll)
 * and @ref editorConfig (terminal tiling, status line, and the global @c E
 * instance). Up to @c ZE_MAX_BUFFERS logical buffers may exist; at most
 * @c ZE_MAX_WINDOWS tiled panes display them (single horizontal or vertical split).
 *
 * @defgroup core Core types and globals
 * @{
 */
#pragma once

#define _DEFAULT_SOURCE
#define _BSD_SOURCE
#define _GNU_SOURCE

#include <stddef.h>
#include <time.h>
#include <termios.h>

/** Editor version string. */
#define ZE_VERSION "2.0.0"
/** Number of spaces used to render a tab character. */
#define ZE_TAB_STOP 2
/** Number of confirmations required to quit with unsaved changes. */
#define ZE_QUIT_TIMES 1
/** Convert an ASCII character to its Control-key equivalent. */
#define CTRL_KEY(k) ((k) & 0x1f)

/** Maximum logical text buffers that may stay open at once. */
#define ZE_MAX_BUFFERS 16
/** Maximum tiled windows (one split yields two panes). */
#define ZE_MAX_WINDOWS 2
/** Scratch filename used for the Guile REPL buffer. */
#define ZE_REPL_BUFFER_NAME "*Guile REPL*.scm"
/** Width of the REPL continuation prompt `"... "`. */
#define ZE_REPL_CONT_COL 4

/**
 * Special key codes interpreted by the editor input loop.
 */
enum editorKey {
  ARROW_LEFT = CTRL_KEY('b'),
  ARROW_RIGHT = CTRL_KEY('f'),
  ARROW_UP = CTRL_KEY('p'),
  ARROW_DOWN = CTRL_KEY('n'),
  PAGE_UP = CTRL_KEY('g'),
  PAGE_DOWN = CTRL_KEY('v'),
  HOME_KEY = CTRL_KEY('a'),
  END_KEY = CTRL_KEY('e'),
  BACKSPACE = 127,
  /** Internal code for the pane-close chord after CSI decoding. */
  CLOSE_WINDOW_KEY = 0x1e
};

/**
 * Categories of syntax highlighting used to map to terminal colors.
 */
enum editorHighlight {
  HL_NORMAL = 0,
  HL_COMMENT,
  HL_MLCOMMENT,
  HL_KEYWORD1,
  HL_KEYWORD2,
  HL_STRING,
  HL_NUMBER,
  HL_MATCH,
  HL_DIRECTORY
};

/**
 * Per-row kind used to color directory listings.
 */
enum editorRowKind {
  ROW_KIND_NORMAL = 0,
  ROW_KIND_DIRECTORY,
  ROW_KIND_FILE
};

/** Enable number highlighting for a language. */
#define HL_HIGHLIGHT_NUMBERS (1<<0)
/** Enable string highlighting for a language. */
#define HL_HIGHLIGHT_STRINGS (1<<1)

/**
 * Language-specific syntax highlighting definition.
 */
struct editorSyntax {
  char *filetype;
  char **filematch;
  char **keywords;
  char *singleline_comment_start;
  char *multiline_comment_start;
  char *multiline_comment_end;
  int flags;
};

/**
 * A single editable row of text and its rendered state.
 */
typedef struct erow {
  int idx;
  int size;
  int rsize;
  char *chars;
  char *render;
  unsigned char *hl;
  int hl_open_comment;
  /** Directory-listing kind: normal, directory, or file. */
  int kind;
} erow;

/**
 * Editable document: text rows, cursor, horizontal scroll, filename, and syntax.
 *
 * Each pane shows one open buffer; several buffers may stay loaded while a
 * window cycles which one it displays. Input and Scheme buffer APIs apply to
 * the focused window's buffer (see editor_current_buffer()).
 */
struct editorBuffer {
  int cx, cy;
  int rx;
  int rowoff;
  int coloff;
  int numrows;
  erow *row;
  int dirty;
  char *filename;
  struct editorSyntax *syntax;
  /** Non-zero when this buffer is a directory listing. */
  int directory;
  /** Non-zero when key-driven edits are ignored. */
  int readonly;
  /** Non-zero when this buffer is the Guile REPL transcript. */
  int repl;
  /** Row of the first editable REPL input cell. */
  int repl_input_row;
  /** Column of the first editable REPL input cell. */
  int repl_input_col;
  /** Column of the first editable cell on a continuation row. */
  int repl_cont_col;
};

/**
 * Layout of the two panes when a split is active.
 */
typedef enum zeSplitAxis {
  ZE_SPLIT_NONE = 0,
  ZE_SPLIT_VERTICAL,
  ZE_SPLIT_HORIZONTAL
} zeSplitAxis;

/**
 * One tiled pane: which buffer to draw and its geometry in terminal cells.
 *
 * @c screenrows and @c screencols are the dimensions of the editable area for
 * this pane (used for clipping and scrolling). @c row0 and @c col0 place the
 * pane within the terminal's content region (rows above the status bar).
 */
struct editorWindow {
  /** Index into @ref editorConfig::buffers. */
  int buffer_idx;
  /** 0-based row of the top content cell (within the content area, not counting status bar). */
  int row0;
  /** 0-based column of the left edge of the pane. */
  int col0;
  int screenrows;
  int screencols;
};

/**
 * Global editor runtime: buffer pool, window tiling, terminal size, and UI chrome.
 *
 * The transient message and status text apply to the whole editor; filename and
 * line metadata shown in the status bar come from the focused buffer.
 */
struct editorConfig {
  struct editorBuffer buffers[ZE_MAX_BUFFERS];
  int buffer_count;
  struct editorWindow windows[ZE_MAX_WINDOWS];
  int nwindows;
  /** Index into @c windows for keyboard focus and cursor placement. */
  int focus;
  zeSplitAxis split_axis;
  /** Total content rows (terminal rows minus status + message bars). */
  int screenrows;
  /** Full terminal width in columns (status bar spans this width). */
  int screencols;
  int term_rows;
  int term_cols;
  char statusmsg[150];
  time_t statusmsg_time;
  struct termios orig_termios;
  /** Buffer index that REPL forms evaluate against, or -1 if none. */
  int repl_source_idx;
};

/** Global editor state (defined in state.c). */
extern struct editorConfig E;

/** @} */

