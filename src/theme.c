/**
 * @file theme.c
 * @brief Runtime registry of named highlight-color themes.
 * @ingroup theme
 */
#include <stdlib.h>
#include <string.h>

#include "theme.h"

struct editorTheme {
  char *name;
  int colors[THEME_CLASS_COUNT];
  int background;
};

static struct editorTheme **theme_registry = NULL;
static int theme_registry_count = 0;
static int theme_registry_cap = 0;
static int active_theme = -1;

static struct editorTheme *find_theme_by_name(const char *name) {
  if (name == NULL) {
    return NULL;
  }
  for (int i = 0; i < theme_registry_count; i++) {
    if (theme_registry[i]->name && strcmp(theme_registry[i]->name, name) == 0) {
      return theme_registry[i];
    }
  }
  return NULL;
}

int editorThemeColor(int hl) {
  if (active_theme < 0 || active_theme >= theme_registry_count) {
    return THEME_COLOR_DEFAULT;
  }
  if (hl < 0 || hl >= THEME_CLASS_COUNT) {
    return THEME_COLOR_DEFAULT;
  }
  return theme_registry[active_theme]->colors[hl];
}

int editorThemeBackground(void) {
  if (active_theme < 0 || active_theme >= theme_registry_count) {
    return THEME_COLOR_DEFAULT;
  }
  return theme_registry[active_theme]->background;
}

int editorThemeRegister(char *name, const int *colors, int background) {
  if (name == NULL || colors == NULL) {
    free(name);
    return -1;
  }

  struct editorTheme *slot = find_theme_by_name(name);
  if (slot != NULL) {
    free(name);
    memcpy(slot->colors, colors, sizeof(slot->colors));
    slot->background = background;
    return 0;
  }

  if (theme_registry_count == theme_registry_cap) {
    int next_cap = theme_registry_cap == 0 ? 4 : theme_registry_cap * 2;
    struct editorTheme **next =
        realloc(theme_registry, (size_t)next_cap * sizeof(*next));
    if (next == NULL) {
      free(name);
      return -1;
    }
    theme_registry = next;
    theme_registry_cap = next_cap;
  }

  slot = calloc(1, sizeof(*slot));
  if (slot == NULL) {
    free(name);
    return -1;
  }
  slot->name = name;
  memcpy(slot->colors, colors, sizeof(slot->colors));
  slot->background = background;
  theme_registry[theme_registry_count] = slot;
  if (active_theme < 0) {
    active_theme = theme_registry_count;
  }
  theme_registry_count++;
  return 0;
}

int editorThemeActivate(const char *name) {
  if (name == NULL) {
    return -1;
  }
  for (int i = 0; i < theme_registry_count; i++) {
    if (theme_registry[i]->name && strcmp(theme_registry[i]->name, name) == 0) {
      active_theme = i;
      return 0;
    }
  }
  return -1;
}

int editorThemeCount(void) {
  return theme_registry_count;
}

const char *editorThemeName(int index) {
  if (index < 0 || index >= theme_registry_count) {
    return NULL;
  }
  return theme_registry[index]->name;
}

void editorThemeShutdown(void) {
  for (int i = 0; i < theme_registry_count; i++) {
    free(theme_registry[i]->name);
    free(theme_registry[i]);
    theme_registry[i] = NULL;
  }
  free(theme_registry);
  theme_registry = NULL;
  theme_registry_count = 0;
  theme_registry_cap = 0;
  active_theme = -1;
}
