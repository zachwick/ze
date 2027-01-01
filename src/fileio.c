/**
 * @file fileio.c
 * @brief Load/save paths into the focused buffer; serialize rows for hooks.
 * @ingroup fileio
 */
#include "ze.h"

#include <stdio.h>
#include <errno.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>
#include <dirent.h>
#include <fcntl.h>
#include "row.h"
#include "status.h"
#include "syntax.h"
#include "hooks.h"
#include "input.h"
#include "state.h"
#include "plugins.h"

/**
 * @brief Concatenate all rows of @a b with newline separators (no trailing newline after last row).
 * @ingroup fileio
 */
char* editorRowsToString(struct editorBuffer *b, int *buflen) {
  int totlen = 0;
  for (int j = 0; j < b->numrows; j++) {
    totlen += b->row[j].size + 1;
  }
  *buflen = totlen;
  char *buf = malloc((size_t)totlen + 1);
  if (!buf) {
    return NULL;
  }
  char *p = buf;
  for (int j = 0; j < b->numrows; j++) {
    memcpy(p, b->row[j].chars, b->row[j].size);
    p += b->row[j].size;
    *p = '\n';
    p++;
  }
  *p = '\0';
  return buf;
}

static int _true_selector(const struct dirent *empty) {
  (void)empty;
  return 1;
}

/**
 * @brief Fill @a b with the names in its directory filename.
 * @return Entry count, or -1 if the listing failed.
 */
static int editor_fill_directory(struct editorBuffer *b) {
  struct dirent **dits;
  int num_files = scandir(b->filename, &dits, _true_selector, alphasort);
  if (num_files < 0) {
    return -1;
  }
  for (int count = 0; count < num_files; ++count) {
    editorInsertRow(b, count, dits[count]->d_name, strlen(dits[count]->d_name));
  }
  for (int count = 0; count < num_files; ++count) {
    free(dits[count]);
  }
  free(dits);
  return num_files;
}

/**
 * @brief Mark @a b as a read-only listing and load its directory names.
 */
static void editor_show_directory_listing(struct editorBuffer *b) {
  b->directory = 1;
  b->readonly = 1;
  preDirOpenHook();
  int num_files = editor_fill_directory(b);
  if (num_files < 0) {
    perror("Error opening directory");
    num_files = 0;
  }
  postDirOpenHook(num_files);
  b->dirty = 0;
  pluginsEnterDirectoryMode();
}

static char *normalize_path(const char *in) {
  if (in == NULL) return NULL;
  const char *start = in;
  while (*start == ' ' || *start == '\t' || *start == '\n' || *start == '\r') start++;
  const char *end = start + strlen(start);
  while (end > start && (end[-1] == ' ' || end[-1] == '\t' || end[-1] == '\n' || end[-1] == '\r')) end--;
  size_t len = (size_t)(end - start);
  if (len > 0 && start[0] == '~') {
    const char *home = getenv("HOME");
    if (home && *home) {
      const char *rest = start + 1;
      size_t home_len = strlen(home);
      size_t rest_len = len - 1;
      char *out = malloc(home_len + rest_len + 1);
      memcpy(out, home, home_len);
      memcpy(out + home_len, rest, rest_len);
      out[home_len + rest_len] = '\0';
      return out;
    }
  }
  char *out = malloc(len + 1);
  memcpy(out, start, len);
  out[len] = '\0';
  return out;
}

static void editor_open_failed(int allocated_new, int previous_idx, char *normalized) {
  if (allocated_new) {
    editor_show_buffer(previous_idx);
    editor_discard_last_buffer();
  } else {
    editor_buffer_clear(editor_current_buffer());
  }
  free(normalized);
}

void editorOpen(char *filename) {
  char *normalized = NULL;
  if (filename == NULL) {
    char *input = editorPrompt("Path to open: (ESC to cancel) %s", NULL);
    if (input == NULL) {
      editorSetStatusMessage("Open cancelled");
      return;
    }
    normalized = normalize_path(input);
    free(input);
    if (normalized == NULL || normalized[0] == '\0') {
      editorSetStatusMessage("Open cancelled");
      free(normalized);
      return;
    }
    filename = normalized;
  }

  int existing = -1;
  for (int i = 0; i < E.buffer_count; i++) {
    if (!E.buffers[i].repl &&
        E.buffers[i].filename != NULL &&
        strcmp(E.buffers[i].filename, filename) == 0) {
      existing = i;
      break;
    }
  }
  if (existing >= 0) {
    editor_show_buffer(existing);
    editorSetStatusMessage("Switched to already open file");
    free(normalized);
    return;
  }

  int previous_idx = editor_focused_window()->buffer_idx;
  int allocated_new = 0;
  if (!editor_focused_buffer_is_unused()) {
    int new_idx = editor_add_buffer();
    if (new_idx < 0) {
      editorSetStatusMessage("Cannot open file: buffer pool is full");
      free(normalized);
      return;
    }
    editor_show_buffer(new_idx);
    allocated_new = 1;
  } else {
    editor_buffer_clear(editor_current_buffer());
  }

  struct editorBuffer *b = editor_current_buffer();
  b->filename = strdup(filename);
  editorSelectSyntaxHighlight(b);

  FILE *fp = NULL;
  char *line = NULL;
  size_t linecap = 0;
  ssize_t linelen;
  struct stat s;

  if (stat(b->filename, &s) == 0) {
    if (s.st_mode & S_IFDIR) {
      editor_show_directory_listing(b);
      free(normalized);
      return;
    } else if (s.st_mode & S_IFREG) {
      preFileOpenHook();
      fp = fopen(filename, "r");
      if (!fp) {
        editorSetStatusMessage("Error opening specified file");
        editor_open_failed(allocated_new, previous_idx, normalized);
        return;
      }
      while ((linelen = getline(&line, &linecap, fp)) != -1) {
        while (linelen > 0 && (line[linelen - 1] == '\n' || line[linelen - 1] == '\r')) {
          linelen--;
        }
        editorInsertRow(b, b->numrows, line, (size_t)linelen);
      }
      postFileOpenHook();
    } else {
      editorSetStatusMessage("Unknown object at filepath");
      editor_open_failed(allocated_new, previous_idx, normalized);
      return;
    }
  } else {
    editorSetStatusMessage("Error determining type of object at filepath: %s", strerror(errno));
    editor_open_failed(allocated_new, previous_idx, normalized);
    return;
  }

  free(line);
  if (fp) {
    fclose(fp);
  }
  free(normalized);
  b->dirty = 0;
}

void editorOpenRepl(void) {
  if (E.nwindows > 0 && !editor_current_buffer()->repl) {
    E.repl_source_idx = editor_focused_window()->buffer_idx;
  }

  int repl_idx = editor_find_repl_buffer();
  if (repl_idx < 0) {
    repl_idx = editor_add_buffer();
    if (repl_idx < 0) {
      editorSetStatusMessage("Cannot open REPL: buffer pool is full");
      return;
    }
    struct editorBuffer *b = &E.buffers[repl_idx];
    b->filename = strdup(ZE_REPL_BUFFER_NAME);
    if (b->filename == NULL) {
      editor_discard_last_buffer();
      editorSetStatusMessage("Cannot open REPL: out of memory");
      return;
    }
    b->repl = 1;
    b->repl_cont_col = ZE_REPL_CONT_COL;
    editorSelectSyntaxHighlight(b);
    b->dirty = 0;
  }

  int visible = editor_window_showing_buffer(repl_idx);
  if (visible >= 0) {
    E.focus = visible;
  } else if (E.nwindows <= 1) {
    editor_split_horizontal();
    editor_show_buffer(repl_idx);
  } else {
    editor_show_buffer(repl_idx);
  }

  pluginsEnterReplMode();
  editor_current_buffer()->dirty = 0;
}

void editorOpenDirectoryHere(char *filename) {
  if (filename == NULL) {
    editorSetStatusMessage("Cannot open directory: missing path");
    return;
  }
  char *normalized = normalize_path(filename);
  if (normalized == NULL || normalized[0] == '\0') {
    editorSetStatusMessage("Cannot open directory: missing path");
    free(normalized);
    return;
  }

  struct stat s;
  if (stat(normalized, &s) != 0 || !(s.st_mode & S_IFDIR)) {
    editorSetStatusMessage("Not a directory: %s", normalized);
    free(normalized);
    return;
  }

  struct editorBuffer *b = editor_current_buffer();
  editor_buffer_clear(b);
  b->filename = strdup(normalized);
  editorSelectSyntaxHighlight(b);
  editor_show_directory_listing(b);
  free(normalized);
}

void editorSave(void) {
  struct editorBuffer *b = editor_current_buffer();
  if (b->repl) {
    editorSetStatusMessage("Cannot save the Guile REPL");
    return;
  }
  if (b->directory || b->readonly) {
    editorSetStatusMessage("Cannot save a directory listing");
    return;
  }
  if (b->filename == NULL) {
    char *prompted = editorPrompt("Save as: (ESC to cancel) %s", NULL);
    if (prompted == NULL || prompted[0] == '\0') {
      editorSetStatusMessage("Save aborted");
      free(prompted);
      return;
    }
    b->filename = prompted;
    editorSelectSyntaxHighlight(b);
  }
  editorPreSaveHook();
  int len;
  char *buf = editorRowsToString(b, &len);
  if (!buf && len > 0) {
    editorSetStatusMessage("Out of memory");
    return;
  }
  int fd = open(b->filename, O_RDWR | O_CREAT, 0644);
  if (fd != -1) {
    if (ftruncate(fd, len) != -1) {
      if (write(fd, buf, len) == (ssize_t)len) {
        close(fd);
        free(buf);
        b->dirty = 0;
        editorSetStatusMessage("%d bytes written to disk", len);
        editorPostSaveHook();
        return;
      }
    }
    close(fd);
  }
  free(buf);
  editorSetStatusMessage("Can't save! I/O error: %s", strerror(errno));
}
