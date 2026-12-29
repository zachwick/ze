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
#include <strings.h>
#include <sys/stat.h>
#include <unistd.h>
#include <dirent.h>
#include <fcntl.h>
#include "row.h"
#include "status.h"
#include "syntax.h"
#include "hooks.h"
#include "templates.h"
#include "input.h"
#include "state.h"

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

void editorCloneTemplate(void) {
  struct editorBuffer *b = editor_current_buffer();
  FILE *templateFile = NULL;
  char *template = editorPrompt("Select Template: (N)otes | (R)eadme %s", NULL);
  if (template == NULL) {
    editorSetStatusMessage("Template selection cancelled");
    return;
  }
  if (strcasecmp(template, "n") == 0) {
    editorSetStatusMessage("Load Notes template");
    templateFile = notes_template ? fopen(notes_template, "r") : NULL;
  } else if (strcasecmp(template, "r") == 0) {
    editorSetStatusMessage("Load README template");
    templateFile = readme_template ? fopen(readme_template, "r") : NULL;
  } else {
    editorSetStatusMessage("Template not found");
    free(template);
    return;
  }
  free(template);
  if (!templateFile) {
    editorSetStatusMessage("Error opening template");
    return;
  }
  char *line = NULL;
  size_t linecap = 0;
  ssize_t linelen;
  while ((linelen = getline(&line, &linecap, templateFile)) != -1) {
    while (linelen > 0 && (line[linelen - 1] == '\n' || line[linelen - 1] == '\r')) {
      linelen--;
    }
    editorInsertRow(b, b->numrows, line, (size_t)linelen);
  }
  free(line);
  fclose(templateFile);
  b->dirty = 0;
}

static int _true_selector(const struct dirent *empty) {
  (void)empty;
  return 1;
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

void editorOpen(char *filename) {
  struct editorBuffer *b = editor_current_buffer();
  char *normalized = NULL;
  if (filename == NULL) {
    char *input = editorPrompt("Path to open: (ESC to cancel) %s", NULL);
    if (input == NULL) {
      editorSetStatusMessage("Open cancelled");
      return;
    }
    normalized = normalize_path(input);
    free(input);
    filename = normalized;
    editor_buffer_clear(b);
  } else {
    editor_buffer_clear(b);
  }

  b->filename = strdup(filename);
  editorSelectSyntaxHighlight(b);

  FILE *fp = NULL;
  char *line = NULL;
  size_t linecap = 0;
  ssize_t linelen;
  struct stat s;

  if (stat(b->filename, &s) == 0) {
    if (s.st_mode & S_IFDIR) {
      preDirOpenHook();
      struct dirent **dits;
      int num_files = scandir(b->filename, &dits, _true_selector, alphasort);
      if (num_files >= 0) {
        for (int count = 0; count < num_files; ++count) {
          editorInsertRow(b, count, dits[count]->d_name, strlen(dits[count]->d_name));
        }
        for (int count = 0; count < num_files; ++count) {
          free(dits[count]);
        }
        free(dits);
      } else {
        perror("Error opening directory");
      }
      postDirOpenHook(num_files);
      b->dirty = 0;
      free(normalized);
      return;
    } else if (s.st_mode & S_IFREG) {
      preFileOpenHook();
      fp = fopen(filename, "r");
      if (!fp) {
        editorSetStatusMessage("Error opening specified file");
        free(normalized);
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
      free(normalized);
      return;
    }
  } else {
    editorSetStatusMessage("Error determining type of object at filepath: %s", strerror(errno));
    free(normalized);
    return;
  }

  free(line);
  if (fp) {
    fclose(fp);
  }
  free(normalized);
  b->dirty = 0;
}

void editorSave(void) {
  struct editorBuffer *b = editor_current_buffer();
  if (b->filename == NULL) {
    char *prompted = editorPrompt("Save as: (ESC to cancel) %s", NULL);
    if (prompted == NULL) {
      editorSetStatusMessage("Save aborted");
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
