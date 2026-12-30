/**
 * @file terminal.c
 * @brief Raw terminal mode, key decoding, and window size (uses @c E.orig_termios).
 * @ingroup terminal
 */
#include <errno.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <unistd.h>

#include "terminal.h"

extern struct editorConfig E;

/**
 * @brief Map a control-modified key code back to the legacy control byte.
 * @return Control byte, or -1 if @p code has no legacy control mapping.
 */
static int legacy_ctrl_code(int code) {
  if (code >= 'A' && code <= 'Z') {
    code = code - 'A' + 'a';
  }
  if (code >= 'a' && code <= 'z') {
    return CTRL_KEY(code);
  }
  switch (code) {
  case ' ':
  case '2':
  case '@':
    return 0;
  case '[':
  case '3':
    return 27;
  case '\\':
  case '4':
    return 28;
  case ']':
  case '5':
    return 29;
  case '^':
  case '6':
    return 30;
  case '-':
  case '_':
  case '/':
  case '7':
    return 31;
  case '?':
  case '8':
    return 127;
  default:
    return -1;
  }
}

/**
 * @brief Parse a decimal integer and advance @p p.
 * @return 1 on success, 0 if no digits were present.
 */
static int parse_csi_number(const char **p, int *out) {
  if (**p < '0' || **p > '9') {
    return 0;
  }
  int value = 0;
  while (**p >= '0' && **p <= '9') {
    value = value * 10 + (**p - '0');
    (*p)++;
  }
  *out = value;
  return 1;
}

/**
 * @brief Decode a CSI key sequence into an editor key.
 *
 * Modified-key reporting turns Ctrl-letter and Ctrl-+ into CSI sequences.
 * Those are mapped back to the legacy control bytes the rest of the editor
 * already handles. Ctrl with + or = closes a split pane.
 *
 * @param seq CSI body beginning with '['.
 * @return Decoded key, or ESC if the sequence is not recognized.
 */
static char decode_csi_sequence(const char *seq) {
  int n = (int)strlen(seq);
  if (n == 2) {
    switch (seq[1]) {
    case 'A': return ARROW_UP;
    case 'B': return ARROW_DOWN;
    case 'C': return ARROW_RIGHT;
    case 'D': return ARROW_LEFT;
    case 'H': return HOME_KEY;
    case 'F': return END_KEY;
    }
  } else if (n == 3 && seq[2] == '~') {
    switch (seq[1]) {
    case '1': return HOME_KEY;
    case '4': return END_KEY;
    case '5': return PAGE_UP;
    case '6': return PAGE_DOWN;
    case '7': return HOME_KEY;
    case '8': return END_KEY;
    }
  }

  const char *p = seq + 1;
  int first = 0;
  int mods = 1;
  int code = 0;
  if (!parse_csi_number(&p, &first)) {
    return '\x1b';
  }

  if (first == 27 && *p == ';') {
    /* xterm modifyOtherKeys: CSI 27 ; modifiers ; code ~ */
    p++;
    if (!parse_csi_number(&p, &mods) || *p != ';') {
      return '\x1b';
    }
    p++;
    if (!parse_csi_number(&p, &code) || *p != '~' || p[1] != '\0') {
      return '\x1b';
    }
  } else if (seq[n - 1] == 'u') {
    /* Kitty / CSI-u: CSI code [:shifted] ; modifiers [:event] u */
    code = first;
    if (*p == ':') {
      int shifted = 0;
      p++;
      if (parse_csi_number(&p, &shifted) && (shifted == '+' || shifted == '=')) {
        code = shifted;
      } else {
        while (*p != '\0' && *p != ';' && *p != 'u') {
          p++;
        }
      }
    }
    if (*p == ';') {
      p++;
      if (!parse_csi_number(&p, &mods)) {
        mods = 1;
      }
      while (*p != '\0' && *p != 'u') {
        p++;
      }
    }
    if (*p != 'u' || p[1] != '\0') {
      return '\x1b';
    }
  } else {
    return '\x1b';
  }

  int modbits = mods > 0 ? mods - 1 : 0;
  int ctrl = (modbits & 4) != 0;
  if (ctrl && (code == '+' || code == '=')) {
    return CLOSE_WINDOW_KEY;
  }
  if (ctrl) {
    int mapped = legacy_ctrl_code(code);
    if (mapped >= 0) {
      return (char)mapped;
    }
  }
  if (code == 27 && modbits == 0) {
    return '\x1b';
  }
  return '\x1b';
}

/**
 * @brief Abort the program after resetting the screen and printing perror.
 * @ingroup terminal
 *
 * Clears the screen, moves the cursor home, prints a perror() message for @p s,
 * and exits with code 1.
 *
 * @param[in] s Message passed to perror(). Must be a NUL-terminated string.
 */
void die(const char *s) {
  write(STDOUT_FILENO, "\x1b[0m", 4);
  write(STDOUT_FILENO, "\x1b[2J", 4);
  write(STDOUT_FILENO, "\x1b[H", 3);
  perror(s);
  exit(1);
}

/**
 * @brief Restore the screen, print a startup error, and exit.
 * @ingroup terminal
 *
 * Unlike die(), this prints @p fmt directly so configuration errors are not
 * passed through perror().
 *
 * @param[in] fmt printf-style format string.
 * @param[in] ... Format arguments.
 */
void editorFatal(const char *fmt, ...) {
  va_list ap;
  write(STDOUT_FILENO, "\x1b[0m", 4);
  write(STDOUT_FILENO, "\x1b[2J", 4);
  write(STDOUT_FILENO, "\x1b[H", 3);
  fputs("ze: ", stderr);
  va_start(ap, fmt);
  vfprintf(stderr, fmt, ap);
  va_end(ap);
  fputc('\n', stderr);
  exit(1);
}

/**
 * @brief Restore cooked terminal mode.
 * @ingroup terminal
 *
 * Restores original termios captured in @c E.orig_termios. On failure, calls die().
 *
 * @sa enableRawMode()
 */
void disableRawMode(void) {
  /* Restore the default key encoding before leaving raw mode. */
  write(STDOUT_FILENO, "\x1b[0m", 4);
  write(STDOUT_FILENO, "\x1b[>4;0m", 7);
  write(STDOUT_FILENO, "\x1b[<u", 4);
  if (tcsetattr(STDIN_FILENO, TCSAFLUSH, &E.orig_termios) == -1) {
    die("tcsetattr");
  }
}

/**
 * @brief Enable raw terminal mode and register an atexit handler.
 * @ingroup terminal
 *
 * Captures current termios into @c E.orig_termios, registers atexit handler to
 * restore it, and configures raw input/output settings.
 *
 * @post Raw mode active; on failure, terminates via die().
 * @sa disableRawMode()
 */
void enableRawMode(void) {
  if (tcgetattr(STDIN_FILENO, &E.orig_termios) == -1) {
    die("tcgetattr");
  }
  atexit(disableRawMode);

  struct termios raw = E.orig_termios;
  raw.c_iflag &= ~(BRKINT | ICRNL | INPCK | ISTRIP | IXON);
  raw.c_oflag &= ~(OPOST);
  raw.c_cflag |= ~(CS8);
  raw.c_lflag &= ~(ECHO | ICANON | IEXTEN | ISIG);
  raw.c_cc[VMIN] = 0;
  raw.c_cc[VTIME] = 1;

  if (tcsetattr(STDIN_FILENO, TCSAFLUSH, &raw) == -1) {
    die("tcsetattr");
  }
  /* Ask the terminal to report modified keys such as Ctrl-+ as CSI sequences.
   * A raw Ctrl-+ is otherwise indistinguishable from '+'. */
  write(STDOUT_FILENO, "\x1b[>4;2m", 7);
  write(STDOUT_FILENO, "\x1b[>1u", 5);
}

/**
 * @brief Read a key, decoding escape sequences into `editorKey` values.
 * @ingroup terminal
 *
 * Blocks until one byte is read; if the byte begins an escape sequence,
 * attempts to parse known sequences into control codes.
 *
 * @return ASCII char or one of the custom key codes (e.g., ARROW_*).
 */
char editorReadKey(void) {
  int nread;
  char c;
  while ((nread = read(STDIN_FILENO, &c, 1)) != 1) {
    if (nread == -1 && errno != EAGAIN) {
      die("read");
    }
  }

  if (c == '\x1b') {
    char seq[32];
    int n = 0;

    if (read(STDIN_FILENO, &seq[0], 1) != 1) {
      return '\x1b';
    }
    n = 1;

    if (seq[0] == '[') {
      while (n < (int)sizeof(seq) - 1) {
        if (read(STDIN_FILENO, &seq[n], 1) != 1) {
          return '\x1b';
        }
        unsigned char b = (unsigned char)seq[n];
        n++;
        if (b >= 0x40 && b <= 0x7e) {
          break;
        }
      }
      seq[n] = '\0';
      return decode_csi_sequence(seq);
    } else if (seq[0] == 'O') {
      if (read(STDIN_FILENO, &seq[1], 1) != 1) {
        return '\x1b';
      }
      switch (seq[1]) {
      case 'H': return HOME_KEY;
      case 'F': return END_KEY;
      }
    }
    return '\x1b';
  } else {
    return c;
  }
}

/**
 * @brief Query the terminal for the current cursor position.
 * @ingroup terminal
 *
 * Sends CSI 6n and parses the response.
 *
 * @param[out] rows Receives 1-based row number.
 * @param[out] cols Receives 1-based column number.
 * @return 0 on success; -1 on failure.
 */
int getCursorPosition(int *rows, int *cols) {
  char buf[32];
  unsigned int i = 0;
  if (write(STDOUT_FILENO, "\x1b[6n", 4) != 4) {
    return -1;
  }
  while (i < sizeof(buf) - 1) {
    if (read(STDIN_FILENO, &buf[i], 1) != 1) {
      break;
    }
    if (buf[i] == 'R') {
      break;
    }
    i++;
  }
  buf[i] = '\0';
  if (buf[0] != '\x1b' || buf[1] != '[') {
    return -1;
  }
  if (sscanf(&buf[2], "%d;%d", rows, cols) != 2) {
    return -1;
  }
  return 0;
}

/**
 * @brief Obtain terminal window size in rows and columns.
 * @ingroup terminal
 *
 * Uses ioctl(TIOCGWINSZ) and falls back to cursor probing if needed.
 *
 * @param[out] rows Receives number of rows.
 * @param[out] cols Receives number of columns.
 * @return 0 on success; -1 on failure.
 * @sa getCursorPosition()
 */
int getWindowSize(int *rows, int *cols) {
  struct winsize ws;
  if (ioctl(STDOUT_FILENO, TIOCGWINSZ, &ws) == -1 || ws.ws_col == 0) {
    if (write(STDOUT_FILENO, "\x1b[999C\x1b[999B", 12) != 12) {
      return -1;
    }
    return getCursorPosition(rows, cols);
  } else {
    *cols = ws.ws_col;
    *rows = ws.ws_row;
    return 0;
  }
}


