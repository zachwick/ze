/**
 * @file syntax.c
 * @brief Syntax highlighting engine implementation.
 * @ingroup syntax
 */
#include <ctype.h>
#include <string.h>
#include <stdlib.h>
#include <sys/stat.h>

#include "ze.h"
#include "syntax.h"
#include "state.h"

static struct editorSyntax **syntax_registry = NULL;
static int syntax_registry_count = 0;
static int syntax_registry_cap = 0;

static char **empty_strv(void) {
  char **v = malloc(sizeof(char *));
  if (v) {
    v[0] = NULL;
  }
  return v;
}

static void free_strv(char **v) {
  if (v == NULL) {
    return;
  }
  for (int i = 0; v[i] != NULL; i++) {
    free(v[i]);
  }
  free(v);
}

static void free_syntax_fields(struct editorSyntax *s) {
  if (s == NULL) {
    return;
  }
  free(s->filetype);
  s->filetype = NULL;
  free_strv(s->filematch);
  s->filematch = NULL;
  free_strv(s->keywords);
  s->keywords = NULL;
  free(s->singleline_comment_start);
  s->singleline_comment_start = NULL;
  free(s->multiline_comment_start);
  s->multiline_comment_start = NULL;
  free(s->multiline_comment_end);
  s->multiline_comment_end = NULL;
  s->flags = 0;
}

static struct editorSyntax *find_syntax_by_name(const char *name) {
  if (name == NULL) {
    return NULL;
  }
  for (int i = 0; i < syntax_registry_count; i++) {
    if (syntax_registry[i]->filetype &&
        strcmp(syntax_registry[i]->filetype, name) == 0) {
      return syntax_registry[i];
    }
  }
  return NULL;
}

static struct editorSyntax *find_syntax_for_filename(const char *filename) {
  if (filename == NULL) {
    return NULL;
  }
  for (int i = 0; i < syntax_registry_count; i++) {
    if (editorSyntaxFilenameMatches(filename, syntax_registry[i]->filematch)) {
      return syntax_registry[i];
    }
  }
  return NULL;
}

static void apply_syntax(struct editorBuffer *b, struct editorSyntax *s) {
  b->syntax = s;
  if (s == NULL) {
    return;
  }
  for (int filerow = 0; filerow < b->numrows; filerow++) {
    editorUpdateSyntax(b, &b->row[filerow]);
  }
}

/**
 * @brief Determine whether a byte is a token separator for highlighting.
 * @ingroup syntax
 *
 * Separators include whitespace, NUL, and common punctuation.
 *
 * @param[in] c Byte value to test.
 * @return Non-zero if @p c is a separator; 0 otherwise.
 */
int is_separator(int c) {
  return isspace(c) || c == '\0' || strchr(",.()+-/*=~%<>[];", c) != NULL;
}

int editorSyntaxFilenameMatches(const char *filename, char **filematch) {
  if (filename == NULL || filematch == NULL) {
    return 0;
  }
  const char *ext = strrchr(filename, '.');
  for (int i = 0; filematch[i] != NULL; i++) {
    int is_ext = (filematch[i][0] == '.');
    if ((is_ext && ext && !strcmp(ext, filematch[i])) ||
        (!is_ext && strstr(filename, filematch[i]))) {
      return 1;
    }
  }
  return 0;
}

struct editorSyntax *editorSyntaxRegister(char *filetype, char **filematch,
                                          char **keywords, char *line_comment,
                                          char *block_start, char *block_end,
                                          int flags) {
  if (filetype == NULL) {
    free_strv(filematch);
    free_strv(keywords);
    free(line_comment);
    free(block_start);
    free(block_end);
    return NULL;
  }
  if (filematch == NULL) {
    filematch = empty_strv();
  }
  if (keywords == NULL) {
    keywords = empty_strv();
  }
  if (filematch == NULL || keywords == NULL) {
    free(filetype);
    free_strv(filematch);
    free_strv(keywords);
    free(line_comment);
    free(block_start);
    free(block_end);
    return NULL;
  }

  struct editorSyntax *slot = find_syntax_by_name(filetype);
  if (slot != NULL) {
    free_syntax_fields(slot);
  } else {
    if (syntax_registry_count == syntax_registry_cap) {
      int next_cap = syntax_registry_cap == 0 ? 8 : syntax_registry_cap * 2;
      struct editorSyntax **next =
          realloc(syntax_registry, (size_t)next_cap * sizeof(*next));
      if (next == NULL) {
        free(filetype);
        free_strv(filematch);
        free_strv(keywords);
        free(line_comment);
        free(block_start);
        free(block_end);
        return NULL;
      }
      syntax_registry = next;
      syntax_registry_cap = next_cap;
    }
    slot = calloc(1, sizeof(*slot));
    if (slot == NULL) {
      free(filetype);
      free_strv(filematch);
      free_strv(keywords);
      free(line_comment);
      free(block_start);
      free(block_end);
      return NULL;
    }
    syntax_registry[syntax_registry_count++] = slot;
  }

  slot->filetype = filetype;
  slot->filematch = filematch;
  slot->keywords = keywords;
  slot->singleline_comment_start = line_comment;
  slot->multiline_comment_start = block_start;
  slot->multiline_comment_end = block_end;
  slot->flags = flags;
  return slot;
}

void editorSyntaxRehighlightAll(void) {
  for (int i = 0; i < E.buffer_count; i++) {
    if (E.buffers[i].filename != NULL) {
      editorSelectSyntaxHighlight(&E.buffers[i]);
    }
  }
}

int editorSyntaxCount(void) {
  return syntax_registry_count;
}

const char *editorSyntaxFiletype(int index) {
  if (index < 0 || index >= syntax_registry_count) {
    return NULL;
  }
  return syntax_registry[index]->filetype;
}

void editorSyntaxShutdown(void) {
  for (int i = 0; i < syntax_registry_count; i++) {
    free_syntax_fields(syntax_registry[i]);
    free(syntax_registry[i]);
    syntax_registry[i] = NULL;
  }
  free(syntax_registry);
  syntax_registry = NULL;
  syntax_registry_count = 0;
  syntax_registry_cap = 0;
}

/**
 * @brief Compute highlighting for one row using @a b's syntax rules.
 * @ingroup syntax
 *
 * Updates @c row->hl from @c b->syntax (comments, strings, numbers, keywords).
 * Propagates multi-line comment state to the following row in @a b when it changes.
 *
 * @param[in]     b   Buffer that owns @a row and syntax definition.
 * @param[in,out] row Row whose @c render buffer has been prepared.
 * @sa editorUpdateRow(), editorSelectSyntaxHighlight()
 */
void editorUpdateSyntax(struct editorBuffer *b, erow *row) {
  row->hl = realloc(row->hl, row->rsize);
  memset(row->hl, HL_NORMAL, row->rsize);
  if (b->directory) {
    if (row->kind == ROW_KIND_DIRECTORY && row->rsize > 0) {
      memset(row->hl, HL_DIRECTORY, row->rsize);
    }
    return;
  }
  if (b->syntax == NULL) {
    return;
  }
  char **keywords = b->syntax->keywords;
  char *scs = b->syntax->singleline_comment_start;
  char *mcs = b->syntax->multiline_comment_start;
  char *mce = b->syntax->multiline_comment_end;

  int scs_len = scs ? (int)strlen(scs) : 0;
  int mcs_len = mcs ? (int)strlen(mcs) : 0;
  int mce_len = mce ? (int)strlen(mce) : 0;

  int prev_sep = 1;
  int in_string = 0;
  int in_comment = (row->idx > 0 && b->row[row->idx - 1].hl_open_comment);

  int i = 0;
  while (i < row->rsize) {
    char c = row->render[i];
    unsigned char prev_hl = (i > 0) ? row->hl[i - 1] : HL_NORMAL;

    if (scs_len && !in_string && !in_comment) {
      if (!strncmp(&row->render[i], scs, scs_len)) {
        memset(&row->hl[i], HL_COMMENT, row->rsize - i);
        break;
      }
    }

    if (mcs_len && mce_len && !in_string) {
      if (in_comment) {
        row->hl[i] = HL_MLCOMMENT;
        if (!strncmp(&row->render[i], mce, mce_len)) {
          memset(&row->hl[i], HL_MLCOMMENT, mce_len);
          i += mce_len;
          in_comment = 0;
          prev_sep = 1;
          continue;
        } else {
          i++;
          continue;
        }
      } else if (!strncmp(&row->render[i], mcs, mcs_len)) {
        memset(&row->hl[i], HL_MLCOMMENT, mcs_len);
        i += mcs_len;
        in_comment = 1;
        continue;
      }
    }

    if (b->syntax->flags & HL_HIGHLIGHT_STRINGS) {
      if (in_string) {
        row->hl[i] = HL_STRING;
        if (c == '\\' && i + 1 < row->rsize) {
          row->hl[i + 1] = HL_STRING;
          i += 2;
          continue;
        }
        if (c == in_string) {
          in_string = 0;
        }
        i++;
        prev_sep = 1;
        continue;
      } else {
        if (c == '"' || c == '\'') {
          in_string = c;
          row->hl[i] = HL_STRING;
          i++;
          continue;
        }
      }
    }

    if (b->syntax->flags & HL_HIGHLIGHT_NUMBERS) {
      if ((isdigit(c) && (prev_sep || prev_hl == HL_NUMBER)) ||
          (c == '.' && prev_hl == HL_NUMBER)) {
        row->hl[i] = HL_NUMBER;
        i++;
        prev_sep = 0;
        continue;
      }
    }

    if (prev_sep && keywords != NULL) {
      int j;
      for (j = 0; keywords[j]; j++) {
        int klen = (int)strlen(keywords[j]);
        int kw2 = klen > 0 && keywords[j][klen - 1] == '|';
        if (kw2) {
          klen--;
        }
        if (klen > 0 && !strncmp(&row->render[i], keywords[j], klen) &&
            is_separator(row->render[i + klen])) {
          memset(&row->hl[i], kw2 ? HL_KEYWORD2 : HL_KEYWORD1, klen);
          i += klen;
          break;
        }
      }
      if (keywords[j] != NULL) {
        prev_sep = 0;
        continue;
      }
    }

    prev_sep = is_separator(c);
    i++;
  }

  int changed = (row->hl_open_comment != in_comment);
  row->hl_open_comment = in_comment;
  if (changed && row->idx + 1 < b->numrows) {
    editorUpdateSyntax(b, &b->row[row->idx + 1]);
  }
}

/**
 * @brief Map a highlight class to an ANSI color code.
 * @ingroup syntax
 *
 * @param[in] hl One of HL_* constants.
 * @return ANSI color code suitable for 30–37 range.
 */
int editorSyntaxToColor(int hl) {
  switch (hl) {
  case HL_COMMENT:
  case HL_MLCOMMENT:
    return 36;
  case HL_KEYWORD1:
    return 33;
  case HL_KEYWORD2:
    return 32;
  case HL_STRING:
    return 35;
  case HL_NUMBER:
    return 31;
  case HL_MATCH:
  case HL_DIRECTORY:
    return 34;
  default:
    return 37;
  }
}

/**
 * @brief Select language rules from @a b->filename and refresh all rows in @a b.
 * @ingroup syntax
 *
 * Sets @c b->syntax to a matching registry entry by extension or substring,
 * lazy-loading a syntax plugin when the registry has no match yet.
 *
 * @param[in,out] b Buffer whose filename drives rule selection.
 */
void editorSelectSyntaxHighlight(struct editorBuffer *b) {
  b->syntax = NULL;
  if (b->filename == NULL) {
    return;
  }

  struct stat st;
  if (stat(b->filename, &st) == 0 && S_ISDIR(st.st_mode)) {
    return;
  }

  struct editorSyntax *s = find_syntax_for_filename(b->filename);
  if (s == NULL) {
    pluginsEnsureSyntaxForFilename(b->filename);
    s = find_syntax_for_filename(b->filename);
  }
  apply_syntax(b, s);
}
