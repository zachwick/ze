/**
 * @file plugins.c
 * @brief Guile/Scheme plugin API, keybindings, and window/split Scheme primitives.
 * @ingroup plugins
 */
#include "ze.h"
#include "plugins.h"

#include <dirent.h>
#include <ctype.h>
#include <stdio.h>
#include <limits.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/stat.h>
#include <libguile.h>
#include "status.h"
#include "input.h"
#include "row.h"
#include "edit.h"
#include "fileio.h"
#include "render.h"
#include "syntax.h"
#include "theme.h"
#include "state.h"
#include "search.h"
#include "init.h"
#include "terminal.h"

static SCM key_bindings[256];
static char *key_specs[256];
static SCM directory_bindings[256];
static SCM repl_bindings[256];

struct template_entry {
  char *name;
  char *key;
  char *path;
  SCM generator;
};

static struct template_entry *templates = NULL;
static int template_count = 0;
static int template_cap = 0;

// Hook registry (optional; falls back to global Scheme names if not set)
static SCM hook_preDirOpen = SCM_BOOL_F;
static SCM hook_postDirOpen = SCM_BOOL_F;
static SCM hook_preFileOpen = SCM_BOOL_F;
static SCM hook_postFileOpen = SCM_BOOL_F;
static SCM hook_preSave = SCM_BOOL_F;
static SCM hook_postSave = SCM_BOOL_F;

struct syntax_plugin_entry {
  char *path;
  char **matches;
  int loaded;
};

static struct syntax_plugin_entry *syntax_plugins = NULL;
static int syntax_plugin_count = 0;
static int syntax_plugin_cap = 0;
static struct syntax_plugin_entry *discovering_plugin = NULL;

static void free_strv(char **v) {
  if (v == NULL) {
    return;
  }
  for (int i = 0; v[i] != NULL; i++) {
    free(v[i]);
  }
  free(v);
}

static char **empty_strv(void) {
  char **v = malloc(sizeof(char *));
  if (v != NULL) {
    v[0] = NULL;
  }
  return v;
}

static char *dup_scm_string(SCM value) {
  if (!scm_is_string(value)) {
    return NULL;
  }
  char *tmp = scm_to_locale_string(value);
  char *out = strdup(tmp);
  free(tmp);
  return out;
}

static char **scm_string_list_to_strv(SCM list, int append_pipe) {
  if (scm_is_false(list) || scm_is_eq(list, SCM_UNDEFINED)) {
    return empty_strv();
  }
  if (!scm_is_true(scm_list_p(list))) {
    return NULL;
  }
  int count = 0;
  for (SCM rest = list; !scm_is_null(rest); rest = scm_cdr(rest)) {
    if (!scm_is_string(scm_car(rest))) {
      return NULL;
    }
    count++;
  }
  char **out = malloc(((size_t)count + 1) * sizeof(char *));
  if (out == NULL) {
    return NULL;
  }
  int i = 0;
  for (SCM rest = list; !scm_is_null(rest); rest = scm_cdr(rest), i++) {
    char *item = dup_scm_string(scm_car(rest));
    if (item == NULL) {
      out[i] = NULL;
      free_strv(out);
      return NULL;
    }
    if (append_pipe) {
      size_t len = strlen(item);
      char *with_pipe = realloc(item, len + 2);
      if (with_pipe == NULL) {
        free(item);
        out[i] = NULL;
        free_strv(out);
        return NULL;
      }
      with_pipe[len] = '|';
      with_pipe[len + 1] = '\0';
      item = with_pipe;
    }
    out[i] = item;
  }
  out[count] = NULL;
  return out;
}

static SCM catch_to_false(void *data, SCM tag, SCM throw_args) {
  (void)data;
  (void)tag;
  (void)throw_args;
  return SCM_BOOL_F;
}

static SCM read_first_form_body(void *data) {
  const char *path = (const char *)data;
  SCM port = scm_open_file(scm_from_locale_string(path),
                           scm_from_locale_string("r"));
  SCM form = scm_read(port);
  scm_close_port(port);
  return form;
}

static SCM eval_form_body(void *data) {
  SCM form = *(SCM *)data;
  return scm_primitive_eval(form);
}

static SCM load_plugin_body(void *data) {
  scm_c_primitive_load((const char *)data);
  return SCM_BOOL_T;
}

/**
 * @brief Build a path under ~/.ze from $HOME.
 * @return 0 on success, -1 if HOME is unset or the path does not fit.
 */
static int ze_home_path(char *out, size_t out_size, const char *relative) {
  const char *home_dir = getenv("HOME");
  int n;

  if (out == NULL || out_size == 0 || relative == NULL) {
    return -1;
  }
  memset(out, 0, out_size);
  if (home_dir == NULL || home_dir[0] == '\0') {
    return -1;
  }
  n = snprintf(out, out_size, "%s/.ze/%s", home_dir, relative);
  if (n < 0 || (size_t)n >= out_size) {
    return -1;
  }
  return 0;
}

/** @return 1 when @p path names a regular file. */
static int ze_regular_file(const char *path) {
  struct stat st;
  return path != NULL && stat(path, &st) == 0 && S_ISREG(st.st_mode);
}

/**
 * @brief Load a Scheme file and abort if evaluation fails.
 */
static void load_scheme_file_or_fatal(const char *path, const char *what) {
  SCM result = scm_c_catch(SCM_BOOL_T, load_plugin_body, (void *)path,
                           catch_to_false, NULL, NULL, NULL);
  if (!scm_is_true(result)) {
    editorFatal("failed to load %s from %s", what, path);
  }
}

/**
 * @brief Abort unless @p relative exists under ~/.ze.
 */
static void require_ze_file(const char *relative) {
  char path[PATH_MAX];
  memset(path, 0, sizeof(path));
  if (ze_home_path(path, sizeof(path), relative) != 0) {
    editorFatal("HOME is not set; cannot locate ~/.ze/%s", relative);
  }
  if (!ze_regular_file(path)) {
    editorFatal("missing required file %s; run make install", path);
  }
}

void pluginsFreeSyntaxIndex(void) {
  for (int i = 0; i < syntax_plugin_count; i++) {
    free(syntax_plugins[i].path);
    free_strv(syntax_plugins[i].matches);
  }
  free(syntax_plugins);
  syntax_plugins = NULL;
  syntax_plugin_count = 0;
  syntax_plugin_cap = 0;
  discovering_plugin = NULL;
}

static int add_syntax_plugin(const char *path) {
  if (syntax_plugin_count == syntax_plugin_cap) {
    int next_cap = syntax_plugin_cap == 0 ? 8 : syntax_plugin_cap * 2;
    struct syntax_plugin_entry *next =
        realloc(syntax_plugins, (size_t)next_cap * sizeof(*next));
    if (next == NULL) {
      return 0;
    }
    syntax_plugins = next;
    syntax_plugin_cap = next_cap;
  }
  struct syntax_plugin_entry *entry = &syntax_plugins[syntax_plugin_count];
  entry->path = strdup(path);
  entry->matches = NULL;
  entry->loaded = 0;
  if (entry->path == NULL) {
    return 0;
  }
  syntax_plugin_count++;
  return 1;
}

static void discoverSyntaxPlugins(void) {
  const char *home_dir = getenv("HOME");
  if (home_dir == NULL) {
    return;
  }
  char syntax_dir[PATH_MAX];
  memset(syntax_dir, 0, sizeof(syntax_dir));
  snprintf(syntax_dir, sizeof(syntax_dir), "%s/.ze/plugins/syntax", home_dir);
  struct stat st;
  if (stat(syntax_dir, &st) != 0 || !(st.st_mode & S_IFDIR)) {
    return;
  }
  struct dirent **entries;
  int num_entries = scandir(syntax_dir, &entries, NULL, alphasort);
  if (num_entries < 0) {
    return;
  }
  for (int i = 0; i < num_entries; i++) {
    struct dirent *entry = entries[i];
    if (!entry) {
      continue;
    }
    const char *name = entry->d_name;
    if (name[0] == '.') {
      free(entry);
      continue;
    }
    const char *ext = strrchr(name, '.');
    if (ext == NULL || strcmp(ext, ".scm") != 0) {
      free(entry);
      continue;
    }
    char plugin_path[PATH_MAX];
    memset(plugin_path, 0, sizeof(plugin_path));
    snprintf(plugin_path, sizeof(plugin_path), "%s/%s", syntax_dir, name);
    if (!add_syntax_plugin(plugin_path)) {
      free(entry);
      continue;
    }
    struct syntax_plugin_entry *plugin =
        &syntax_plugins[syntax_plugin_count - 1];
    SCM form = scm_c_catch(SCM_BOOL_T, read_first_form_body, plugin_path,
                           catch_to_false, NULL, NULL, NULL);
    if (scm_is_true(form) && !scm_is_eq(form, SCM_EOF_VAL)) {
      discovering_plugin = plugin;
      scm_c_catch(SCM_BOOL_T, eval_form_body, &form, catch_to_false, NULL, NULL,
                  NULL);
      discovering_plugin = NULL;
    }
    free(entry);
  }
  free(entries);
}

void pluginsEnsureSyntaxForFilename(const char *filename) {
  if (filename == NULL) {
    return;
  }
  for (int i = 0; i < syntax_plugin_count; i++) {
    if (!editorSyntaxFilenameMatches(filename, syntax_plugins[i].matches)) {
      continue;
    }
    if (!syntax_plugins[i].loaded) {
      syntax_plugins[i].loaded = 1;
      scm_c_catch(SCM_BOOL_T, load_plugin_body, syntax_plugins[i].path,
                  catch_to_false, NULL, NULL, NULL);
    }
    return;
  }
}

/**
 * @brief Fetch a registered hook by name.
 * @ingroup plugins
 *
 * Recognized names: "preDirOpenHook", "postDirOpenHook",
 * "preFileOpenHook", "postFileOpenHook", "preSaveHook", "postSaveHook".
 *
 * @param name C string name of the hook.
 * @return Scheme object for the hook or \c SCM_BOOL_F if unset/unknown.
 */
SCM pluginsGetHook(const char *name) {
  if (name == NULL) return SCM_BOOL_F;
  if (strcmp(name, "preDirOpenHook") == 0) return hook_preDirOpen;
  if (strcmp(name, "postDirOpenHook") == 0) return hook_postDirOpen;
  if (strcmp(name, "preFileOpenHook") == 0) return hook_preFileOpen;
  if (strcmp(name, "postFileOpenHook") == 0) return hook_postFileOpen;
  if (strcmp(name, "preSaveHook") == 0) return hook_preSave;
  if (strcmp(name, "postSaveHook") == 0) return hook_postSave;
  return SCM_BOOL_F;
}

static int parse_keyspec(const char *spec, unsigned char *out_code) {
  if (spec == NULL || out_code == NULL) return 0;
  size_t len = strlen(spec);
  if (len == 3 && (spec[0] == 'C' || spec[0] == 'c') && spec[1] == '-') {
    unsigned char letter = (unsigned char)spec[2];
    if (isalpha(letter)) {
      *out_code = (unsigned char)CTRL_KEY(tolower(letter));
      return 1;
    }
    if (letter == ']' || letter == '|' || letter == '_') {
      *out_code = (unsigned char)CTRL_KEY(letter);
      return 1;
    }
    if (letter == '+') {
      *out_code = (unsigned char)CLOSE_WINDOW_KEY;
      return 1;
    }
  } else if (len == 1) {
    *out_code = (unsigned char)spec[0];
    return 1;
  }
  return 0;
}

/**
 * @brief If a Scheme binding exists for the key, invoke it.
 * @ingroup plugins
 * @param code Key code.
 * @return 1 if a binding was invoked, 0 otherwise.
 */
int pluginsHandleDirectoryKey(unsigned char code) {
  struct editorBuffer *b = editor_current_buffer();
  if (!b->directory) {
    return 0;
  }
  SCM dir_proc = directory_bindings[code];
  if (scm_is_true(dir_proc) && scm_is_true(scm_procedure_p(dir_proc))) {
    scm_call_0(dir_proc);
    return 1;
  }
  return 0;
}

int pluginsHandleReplKey(unsigned char code) {
  struct editorBuffer *b = editor_current_buffer();
  if (!b->repl) {
    return 0;
  }
  SCM repl_proc = repl_bindings[code];
  if (scm_is_true(repl_proc) && scm_is_true(scm_procedure_p(repl_proc))) {
    scm_call_0(repl_proc);
    return 1;
  }
  return 0;
}

int pluginsHandleGlobalKey(unsigned char code) {
  SCM proc = key_bindings[code];
  if (scm_is_true(proc) && scm_is_true(scm_procedure_p(proc))) {
    scm_call_0(proc);
    return 1;
  }
  return 0;
}

int pluginsHandleKey(unsigned char code) {
  if (pluginsHandleDirectoryKey(code)) {
    return 1;
  }
  if (pluginsHandleReplKey(code)) {
    return 1;
  }
  return pluginsHandleGlobalKey(code);
}

/**
 * @brief Call the Scheme directory-mode entry point when a plugin defined it.
 * @ingroup plugins
 */
void pluginsEnterDirectoryMode(void) {
  SCM sym = scm_from_utf8_symbol("directory-mode-enter!");
  scm_gc_protect_object(sym);
  SCM var = scm_module_variable(scm_current_module(), sym);
  scm_gc_unprotect_object(sym);
  if (!scm_is_true(var)) {
    return;
  }
  SCM proc = scm_variable_ref(var);
  if (scm_is_true(proc) && scm_is_true(scm_procedure_p(proc))) {
    scm_gc_protect_object(proc);
    scm_call_0(proc);
    scm_gc_unprotect_object(proc);
  }
}

/**
 * @brief Call the Scheme REPL entry point when a plugin defined it.
 * @ingroup plugins
 */
void pluginsEnterReplMode(void) {
  SCM sym = scm_from_utf8_symbol("repl-mode-enter!");
  scm_gc_protect_object(sym);
  SCM var = scm_module_variable(scm_current_module(), sym);
  scm_gc_unprotect_object(sym);
  if (!scm_is_true(var)) {
    return;
  }
  SCM proc = scm_variable_ref(var);
  if (scm_is_true(proc) && scm_is_true(scm_procedure_p(proc))) {
    scm_gc_protect_object(proc);
    scm_call_0(proc);
    scm_gc_unprotect_object(proc);
  }
}

/**
 * @brief Initialize the in-memory key binding table.
 * @ingroup plugins
 */
void initKeyBindings(void) {
  for (int i = 0; i < 256; i++) {
    key_bindings[i] = SCM_BOOL_F;
    key_specs[i] = NULL;
    directory_bindings[i] = SCM_BOOL_F;
    repl_bindings[i] = SCM_BOOL_F;
  }
}

/**
 * @brief Free stored key-spec strings allocated by bind-key.
 * @ingroup plugins
 */
void freeKeyBindings(void) {
  for (int i = 0; i < 256; i++) {
    if (scm_is_true(key_bindings[i])) {
      scm_gc_unprotect_object(key_bindings[i]);
      key_bindings[i] = SCM_BOOL_F;
    }
    if (scm_is_true(directory_bindings[i])) {
      scm_gc_unprotect_object(directory_bindings[i]);
      directory_bindings[i] = SCM_BOOL_F;
    }
    if (scm_is_true(repl_bindings[i])) {
      scm_gc_unprotect_object(repl_bindings[i]);
      repl_bindings[i] = SCM_BOOL_F;
    }
    free(key_specs[i]);
    key_specs[i] = NULL;
  }
}

/**
 * @brief Load the shipped default keymap before user config and plugins.
 * @ingroup plugins
 */
void loadKeymap(void) {
  char keymap_path[PATH_MAX];
  memset(keymap_path, 0, sizeof(keymap_path));
  require_ze_file("plugins/keymap.scm");
  if (ze_home_path(keymap_path, sizeof(keymap_path), "plugins/keymap.scm") != 0) {
    editorFatal("HOME is not set; cannot locate ~/.ze/plugins/keymap.scm");
  }
  load_scheme_file_or_fatal(keymap_path, "the default keymap");
}

/**
 * @brief Load top-level Scheme plugins except the keymap, status, and helper plugins, then discover syntax plugins.
 * @ingroup plugins
 */
void loadPlugins(void) {
  const char *home_dir = getenv("HOME");
  if (home_dir == NULL) return;
  char plugins_dir[PATH_MAX];
  memset(plugins_dir, 0, sizeof(plugins_dir));
  snprintf(plugins_dir, sizeof(plugins_dir), "%s/.ze/plugins", home_dir);
  struct stat st;
  if (stat(plugins_dir, &st) == 0 && (st.st_mode & S_IFDIR)) {
    struct dirent **entries;
    int num_entries = scandir(plugins_dir, &entries, NULL, alphasort);
    if (num_entries >= 0) {
      for (int i = 0; i < num_entries; i++) {
        struct dirent *entry = entries[i];
        if (!entry) continue;
        const char *name = entry->d_name;
        if (name[0] == '.') { free(entry); continue; }
        if (strcmp(name, "keymap.scm") == 0 || strcmp(name, "status.scm") == 0 ||
            strcmp(name, "commands.scm") == 0) {
          free(entry);
          continue;
        }
        const char *ext = strrchr(name, '.');
        if (ext == NULL || strcmp(ext, ".scm") != 0) { free(entry); continue; }
        char plugin_path[PATH_MAX];
        memset(plugin_path, 0, sizeof(plugin_path));
        snprintf(plugin_path, sizeof(plugin_path), "%s/%s", plugins_dir, name);
        scm_c_primitive_load(plugin_path);
        free(entry);
      }
      free(entries);
    }
  }
  discoverSyntaxPlugins();
}

/**
 * @brief Load the shipped status formatter before user config and plugins.
 * @ingroup plugins
 */
void loadStatusPlugin(void) {
  char status_path[PATH_MAX];
  memset(status_path, 0, sizeof(status_path));
  require_ze_file("plugins/status.scm");
  if (ze_home_path(status_path, sizeof(status_path), "plugins/status.scm") != 0) {
    editorFatal("HOME is not set; cannot locate ~/.ze/plugins/status.scm");
  }
  load_scheme_file_or_fatal(status_path, "the status plugin");
}

/**
 * @brief Load shared Scheme helpers before user config and other plugins.
 * @ingroup plugins
 */
void loadCommandsPlugin(void) {
  char commands_path[PATH_MAX];
  memset(commands_path, 0, sizeof(commands_path));
  require_ze_file("plugins/commands.scm");
  if (ze_home_path(commands_path, sizeof(commands_path), "plugins/commands.scm") != 0) {
    editorFatal("HOME is not set; cannot locate ~/.ze/plugins/commands.scm");
  }
  load_scheme_file_or_fatal(commands_path, "the shared plugin helpers");
}

/**
 * @brief Load ~/.ze/zerc.scm and require the ze_config procedure.
 * @ingroup plugins
 */
void loadUserConfig(void) {
  char config_path[PATH_MAX];
  SCM symbol;
  memset(config_path, 0, sizeof(config_path));
  SCM var;
  SCM init_func;

  require_ze_file("zerc.scm");
  if (ze_home_path(config_path, sizeof(config_path), "zerc.scm") != 0) {
    editorFatal("HOME is not set; cannot locate ~/.ze/zerc.scm");
  }
  load_scheme_file_or_fatal(config_path, "user config");

  symbol = scm_from_utf8_symbol("ze_config");
  var = scm_module_variable(scm_current_module(), symbol);
  if (scm_is_false(var) || scm_is_false(scm_variable_bound_p(var))) {
    editorFatal("missing Scheme procedure ze_config; define it in %s", config_path);
  }
  init_func = scm_variable_ref(var);
  if (scm_is_false(scm_procedure_p(init_func))) {
    editorFatal("ze_config is not a procedure; fix %s", config_path);
  }
}

/**
 * @brief Abort startup if a required shipped plugin file is missing.
 * @ingroup plugins
 *
 * Called after user config so a missing Directory Mode, editing, or default
 * theme plugin is reported before the main loop starts.
 */
void pluginsRequireRuntime(void) {
  require_ze_file("plugins/directory.scm");
  require_ze_file("plugins/editing.scm");
  require_ze_file("plugins/repl.scm");
  require_ze_file("plugins/themes/default.scm");
}

static int load_theme_plugin(const char *themes_dir, const char *name) {
  char plugin_path[PATH_MAX];
  memset(plugin_path, 0, sizeof(plugin_path));
  snprintf(plugin_path, sizeof(plugin_path), "%s/%s", themes_dir, name);
  struct stat st;
  if (stat(plugin_path, &st) != 0 || !S_ISREG(st.st_mode)) {
    return 0;
  }
  scm_c_primitive_load(plugin_path);
  return 1;
}

/**
 * @brief Load theme plugins from ~/.ze/plugins/themes, with default.scm first.
 * @ingroup plugins
 */
void loadThemePlugins(void) {
  const char *home_dir = getenv("HOME");
  if (home_dir == NULL) {
    return;
  }
  char themes_dir[PATH_MAX];
  memset(themes_dir, 0, sizeof(themes_dir));
  snprintf(themes_dir, sizeof(themes_dir), "%s/.ze/plugins/themes", home_dir);
  struct stat st;
  if (stat(themes_dir, &st) != 0 || !(st.st_mode & S_IFDIR)) {
    return;
  }
  load_theme_plugin(themes_dir, "default.scm");
  struct dirent **entries;
  int num_entries = scandir(themes_dir, &entries, NULL, alphasort);
  if (num_entries < 0) {
    return;
  }
  for (int i = 0; i < num_entries; i++) {
    struct dirent *entry = entries[i];
    if (!entry) {
      continue;
    }
    const char *name = entry->d_name;
    if (name[0] == '.') {
      free(entry);
      continue;
    }
    if (strcmp(name, "default.scm") == 0) {
      free(entry);
      continue;
    }
    const char *ext = strrchr(name, '.');
    if (ext == NULL || strcmp(ext, ".scm") != 0) {
      free(entry);
      continue;
    }
    load_theme_plugin(themes_dir, name);
    free(entry);
  }
  free(entries);
}

/**
 * @brief Load template plugins from ~/.ze/plugins/templates.
 * @ingroup plugins
 */
void loadTemplatePlugins(void) {
  const char *home_dir = getenv("HOME");
  if (home_dir == NULL) {
    return;
  }
  char templates_dir[PATH_MAX];
  memset(templates_dir, 0, sizeof(templates_dir));
  snprintf(templates_dir, sizeof(templates_dir), "%s/.ze/plugins/templates", home_dir);
  struct stat st;
  if (stat(templates_dir, &st) != 0 || !(st.st_mode & S_IFDIR)) {
    return;
  }
  struct dirent **entries;
  int num_entries = scandir(templates_dir, &entries, NULL, alphasort);
  if (num_entries < 0) {
    return;
  }
  for (int i = 0; i < num_entries; i++) {
    struct dirent *entry = entries[i];
    if (!entry) {
      continue;
    }
    const char *name = entry->d_name;
    if (name[0] == '.') {
      free(entry);
      continue;
    }
    const char *ext = strrchr(name, '.');
    if (ext == NULL || strcmp(ext, ".scm") != 0) {
      free(entry);
      continue;
    }
    char plugin_path[PATH_MAX];
    memset(plugin_path, 0, sizeof(plugin_path));
    snprintf(plugin_path, sizeof(plugin_path), "%s/%s", templates_dir, name);
    scm_c_primitive_load(plugin_path);
    free(entry);
  }
  free(entries);
}

/**
 * @brief Release registered template names, keys, paths, and generators.
 * @ingroup plugins
 */
void freeTemplates(void) {
  for (int i = 0; i < template_count; i++) {
    free(templates[i].name);
    free(templates[i].key);
    free(templates[i].path);
    if (scm_is_true(templates[i].generator)) {
      scm_gc_unprotect_object(templates[i].generator);
    }
  }
  free(templates);
  templates = NULL;
  template_count = 0;
  template_cap = 0;
}

/**
 * @brief Bind a key specification to a Scheme procedure.
 * @ingroup plugins
 * @note Scheme procedure: bind-key key-spec proc
 * @param keySpec Scheme string like "C-x", "C-s", or "a".
 * @param proc Scheme procedure to call when the key is pressed.
 * @return \c SCM_BOOL_T on success, \c SCM_BOOL_F on failure.
 */
SCM scmBindKey(SCM keySpec, SCM proc) {
  char *spec = scm_to_locale_string(keySpec);
  unsigned char code = 0;
  if (!parse_keyspec(spec, &code)) {
    free(spec);
    return SCM_BOOL_F;
  }
  if (!scm_is_true(scm_procedure_p(proc))) {
    free(spec);
    return SCM_BOOL_F;
  }
  if (scm_is_true(key_bindings[code])) {
    scm_gc_unprotect_object(key_bindings[code]);
  }
  key_bindings[code] = proc;
  scm_gc_protect_object(proc);
  if (key_specs[code]) { free(key_specs[code]); }
  key_specs[code] = strdup(spec);
  free(spec);
  return SCM_BOOL_T;
}

/**
 * @brief Bind a key that runs only while a directory listing is focused.
 * @ingroup plugins
 * @note Scheme procedure: bind-directory-key! key-spec proc
 * @param keySpec Scheme string like "\r" or "/".
 * @param proc Scheme procedure to call when the key is pressed in directory mode.
 * @return \c SCM_BOOL_T on success, \c SCM_BOOL_F on failure.
 */
SCM scmBindDirectoryKey(SCM keySpec, SCM proc) {
  char *spec = scm_to_locale_string(keySpec);
  unsigned char code = 0;
  if (!parse_keyspec(spec, &code)) {
    free(spec);
    return SCM_BOOL_F;
  }
  if (!scm_is_true(scm_procedure_p(proc))) {
    free(spec);
    return SCM_BOOL_F;
  }
  if (scm_is_true(directory_bindings[code])) {
    scm_gc_unprotect_object(directory_bindings[code]);
  }
  directory_bindings[code] = proc;
  scm_gc_protect_object(proc);
  free(spec);
  return SCM_BOOL_T;
}

/**
 * @brief Bind a key that runs only while the Guile REPL buffer is focused.
 * @ingroup plugins
 * @note Scheme procedure: bind-repl-key! key-spec proc
 * @param keySpec Scheme string like "\r" or "C-p".
 * @param proc Scheme procedure to call when the key is pressed in the REPL.
 * @return \c SCM_BOOL_T on success, \c SCM_BOOL_F on failure.
 */
SCM scmBindReplKey(SCM keySpec, SCM proc) {
  char *spec = scm_to_locale_string(keySpec);
  unsigned char code = 0;
  if (!parse_keyspec(spec, &code)) {
    free(spec);
    return SCM_BOOL_F;
  }
  if (!scm_is_true(scm_procedure_p(proc))) {
    free(spec);
    return SCM_BOOL_F;
  }
  if (scm_is_true(repl_bindings[code])) {
    scm_gc_unprotect_object(repl_bindings[code]);
  }
  repl_bindings[code] = proc;
  scm_gc_protect_object(proc);
  free(spec);
  return SCM_BOOL_T;
}

struct repl_eval_ctx {
  const char *code;
  SCM capture;
  int failed;
};

static SCM repl_eval_body(void *data) {
  struct repl_eval_ctx *ctx = data;
  return scm_c_eval_string(ctx->code);
}

static SCM repl_eval_handler(void *data, SCM tag, SCM throw_args) {
  struct repl_eval_ctx *ctx = data;
  ctx->failed = 1;
  scm_print_exception(ctx->capture, SCM_BOOL_F, tag, throw_args);
  return SCM_UNSPECIFIED;
}

static int repl_value_unspecified(SCM value) {
  return scm_is_eq(value, SCM_UNSPECIFIED) || SCM_UNBNDP(value);
}

/**
 * @brief Evaluate Scheme source, capturing output and the written result.
 * @ingroup plugins
 * @note Scheme procedure: repl-eval source
 * @param code_scm Scheme string of source to evaluate.
 * @return Scheme string containing captured output and the written value or error.
 */
SCM scmReplEval(SCM code_scm) {
  struct repl_eval_ctx ctx;
  SCM old_out;
  SCM old_err;
  SCM result;
  SCM captured;
  SCM written;
  char *code = scm_to_locale_string(code_scm);

  ctx.code = code;
  ctx.capture = scm_open_output_string();
  ctx.failed = 0;
  old_out = scm_current_output_port();
  old_err = scm_current_error_port();
  scm_set_current_output_port(ctx.capture);
  scm_set_current_error_port(ctx.capture);
  result = scm_c_catch(SCM_BOOL_T, repl_eval_body, &ctx, repl_eval_handler, &ctx, NULL, NULL);
  scm_set_current_output_port(old_out);
  scm_set_current_error_port(old_err);
  free(code);

  captured = scm_get_output_string(ctx.capture);
  if (!ctx.failed && !repl_value_unspecified(result)) {
    SCM value_port = scm_open_output_string();
    scm_write(result, value_port);
    written = scm_get_output_string(value_port);
    if (scm_c_string_length(captured) > 0) {
      captured = scm_string_append(scm_list_3(captured, scm_from_utf8_string("\n"), written));
    } else {
      captured = written;
    }
  }
  return captured;
}

/**
 * @brief Open or focus the Guile REPL buffer.
 * @ingroup plugins
 */
void editorExec(void) {
  editorOpenRepl();
}

// ===== Buffer inspection and mutation =====

extern struct editorConfig E;

/**
 * @brief Replace a row's character data and refresh highlighting for the given buffer.
 * @param b     Buffer that owns @p row.
 * @param row   Row to replace.
 * @param text  New UTF-8/Latin-1 line contents (no newline).
 * @param len   Length of @p text.
 */
static void replace_row_text(struct editorBuffer *b, erow *row, const char *text, size_t len) {
  if (row == NULL || b == NULL) {
    return;
  }
  free(row->chars);
  row->chars = malloc(len + 1);
  memcpy(row->chars, text, len);
  row->chars[len] = '\0';
  row->size = (int)len;
  editorUpdateRow(b, row);
  editor_buffer_mark_dirty(b);
}

/**
 * @brief Return the entire focused buffer as a Scheme string.
 * @ingroup plugins
 * @note Scheme procedure: buffer->string
 * @return Scheme string containing the full buffer contents.
 */
SCM scmBufferToString(void) {
  struct editorBuffer *b = editor_current_buffer();
  int len = 0;
  char *buf = editorRowsToString(b, &len);
  if (!buf) {
    return scm_from_locale_string("");
  }
  SCM s = scm_from_locale_stringn(buf, (size_t)len);
  free(buf);
  return s;
}

/**
 * @brief Get the number of lines in the current buffer.
 * @ingroup plugins
 * @note Scheme procedure: buffer-line-count
 * @return Scheme integer line count.
 */
SCM scmBufferLineCount(void) {
  return scm_from_int(editor_current_buffer()->numrows);
}

/**
 * @brief Get the contents of a line by index.
 * @ingroup plugins
 * @note Scheme procedure: get-line idx
 * @param idx_scm Scheme integer line index (0-based).
 * @return Scheme string for the line, or \c SCM_BOOL_F if out of range.
 */
SCM scmGetLine(SCM idx_scm) {
  struct editorBuffer *b = editor_current_buffer();
  int idx = scm_to_int(idx_scm);
  if (idx < 0 || idx >= b->numrows) {
    return SCM_BOOL_F;
  }
  erow *row = &b->row[idx];
  return scm_from_locale_stringn(row->chars, (size_t)row->size);
}

/**
 * @brief Replace the contents of a line.
 * @ingroup plugins
 * @note Scheme procedure: set-line! idx text
 * @param idx_scm Scheme integer line index (0-based).
 * @param str_scm Scheme string new contents.
 * @return \c SCM_BOOL_T on success, \c SCM_BOOL_F if index is out of range.
 */
SCM scmSetLine(SCM idx_scm, SCM str_scm) {
  struct editorBuffer *b = editor_current_buffer();
  int idx = scm_to_int(idx_scm);
  if (idx < 0 || idx >= b->numrows) {
    return SCM_BOOL_F;
  }
  char *text = scm_to_locale_string(str_scm);
  replace_row_text(b, &b->row[idx], text, strlen(text));
  free(text);
  return SCM_BOOL_T;
}

/**
 * @brief Insert a new line at index.
 * @ingroup plugins
 * @note Scheme procedure: insert-line! idx text
 * @param idx_scm Scheme integer index (clamped to [0, line-count]).
 * @param str_scm Scheme string new line text (without trailing newline).
 * @return \c SCM_BOOL_T.
 */
SCM scmInsertLine(SCM idx_scm, SCM str_scm) {
  struct editorBuffer *b = editor_current_buffer();
  int idx = scm_to_int(idx_scm);
  if (idx < 0) idx = 0;
  if (idx > b->numrows) idx = b->numrows;
  char *text = scm_to_locale_string(str_scm);
  editorInsertRow(b, idx, text, strlen(text));
  free(text);
  return SCM_BOOL_T;
}

/**
 * @brief Append a new line at the end of the buffer.
 * @ingroup plugins
 * @note Scheme procedure: append-line! text
 * @param str_scm Scheme string new line text.
 * @return \c SCM_BOOL_T.
 */
SCM scmAppendLine(SCM str_scm) {
  struct editorBuffer *b = editor_current_buffer();
  char *text = scm_to_locale_string(str_scm);
  editorInsertRow(b, b->numrows, text, strlen(text));
  free(text);
  return SCM_BOOL_T;
}

/**
 * @brief Delete a line by index.
 * @ingroup plugins
 * @note Scheme procedure: delete-line! idx
 * @param idx_scm Scheme integer line index (0-based).
 * @return \c SCM_BOOL_T on success, \c SCM_BOOL_F if out of range.
 */
SCM scmDeleteLine(SCM idx_scm) {
  struct editorBuffer *b = editor_current_buffer();
  int idx = scm_to_int(idx_scm);
  if (idx < 0 || idx >= b->numrows) {
    return SCM_BOOL_F;
  }
  editorDelRow(b, idx);
  return SCM_BOOL_T;
}

/**
 * @brief Mark a directory-listing row as a directory or a file.
 * @ingroup plugins
 * @note Scheme procedure: set-line-kind! idx kind
 * @param idx_scm Scheme integer line index (0-based).
 * @param kind_scm Scheme string \c "directory", \c "file", or another value for normal.
 * @return \c SCM_BOOL_T on success, \c SCM_BOOL_F if index is out of range.
 */
SCM scmSetLineKind(SCM idx_scm, SCM kind_scm) {
  struct editorBuffer *b = editor_current_buffer();
  int idx = scm_to_int(idx_scm);
  if (idx < 0 || idx >= b->numrows) {
    return SCM_BOOL_F;
  }
  char *kind = scm_to_locale_string(kind_scm);
  if (strcmp(kind, "directory") == 0) {
    b->row[idx].kind = ROW_KIND_DIRECTORY;
  } else if (strcmp(kind, "file") == 0) {
    b->row[idx].kind = ROW_KIND_FILE;
  } else {
    b->row[idx].kind = ROW_KIND_NORMAL;
  }
  free(kind);
  editorUpdateSyntax(b, &b->row[idx]);
  return SCM_BOOL_T;
}

/**
 * @brief Insert text at the cursor position, interpreting newlines.
 * @ingroup plugins
 * @note Scheme procedure: insert-text! text
 * @param str_scm Scheme string text (may contain newlines).
 * @return \c SCM_BOOL_T.
 */
SCM scmInsertText(SCM str_scm) {
  char *text = scm_to_locale_string(str_scm);
  for (size_t i = 0; text[i] != '\0'; i++) {
    if (text[i] == '\n') editorInsertNewline();
    else editorInsertChar((unsigned char)text[i]);
  }
  free(text);
  return SCM_BOOL_T;
}

/**
 * @brief Insert a single character at the cursor.
 * @ingroup plugins
 * @note Scheme procedure: insert-char! ch
 * @param ch_scm Either a Scheme integer char code or a one-char string.
 * @return \c SCM_BOOL_T.
 */
SCM scmInsertChar(SCM ch_scm) {
  if (scm_is_integer(ch_scm)) {
    int c = scm_to_int(ch_scm);
    editorInsertChar(c);
    return SCM_BOOL_T;
  }
  char *s = scm_to_locale_string(ch_scm);
  if (s[0] != '\0') editorInsertChar((unsigned char)s[0]);
  free(s);
  return SCM_BOOL_T;
}

/**
 * @brief Insert a newline at the cursor position.
 * @ingroup plugins
 * @note Scheme procedure: insert-newline!
 * @return \c SCM_BOOL_T.
 */
SCM scmInsertNewline(void) {
  editorInsertNewline();
  return SCM_BOOL_T;
}

/**
 * @brief Delete the character to the left of the cursor (backspace).
 * @ingroup plugins
 * @note Scheme procedure: delete-char!
 * @return \c SCM_BOOL_T.
 */
SCM scmDeleteChar(void) {
  editorDelChar();
  return SCM_BOOL_T;
}

// ===== Cursor and viewport =====

/**
 * @brief Get current cursor position.
 * @ingroup plugins
 * @note Scheme procedure: get-cursor
 * @return Scheme pair (x . y) in editor column/line coordinates.
 */
SCM scmGetCursor(void) {
  struct editorBuffer *b = editor_current_buffer();
  SCM x = scm_from_int(b->cx);
  SCM y = scm_from_int(b->cy);
  return scm_list_2(x, y);
}

/**
 * @brief Set cursor position, clamped to the current buffer.
 * @ingroup plugins
 * @note Scheme procedure: set-cursor! x y
 * @param x_scm Scheme integer column.
 * @param y_scm Scheme integer line.
 * @return \c SCM_BOOL_T.
 */
SCM scmSetCursor(SCM x_scm, SCM y_scm) {
  struct editorBuffer *b = editor_current_buffer();
  int x = scm_to_int(x_scm);
  int y = scm_to_int(y_scm);
  if (y < 0) y = 0;
  if (y > b->numrows) y = b->numrows;
  b->cy = y;
  int rowlen = (b->cy >= b->numrows) ? 0 : b->row[b->cy].size;
  if (x < 0) x = 0;
  if (x > rowlen) x = rowlen;
  b->cx = x;
  return SCM_BOOL_T;
}

/**
 * @brief Move the cursor in a direction.
 * @ingroup plugins
 * @note Scheme procedure: move-cursor! dir
 * @param dir_scm Scheme string: "left", "right", "up", or "down".
 * @return \c SCM_BOOL_T.
 */
SCM scmMoveCursor(SCM dir_scm) {
  char *dir = scm_to_locale_string(dir_scm);
  if (strcasecmp(dir, "left") == 0) editorMoveCursor(ARROW_LEFT);
  else if (strcasecmp(dir, "right") == 0) editorMoveCursor(ARROW_RIGHT);
  else if (strcasecmp(dir, "up") == 0) editorMoveCursor(ARROW_UP);
  else if (strcasecmp(dir, "down") == 0) editorMoveCursor(ARROW_DOWN);
  free(dir);
  return SCM_BOOL_T;
}

/**
 * @brief Get the focused window content size in rows and columns.
 * @ingroup plugins
 * @note Scheme procedure: screen-size
 * @return Scheme pair (rows . cols) for the active pane (half size when split).
 */
SCM scmScreenSize(void) {
  struct editorWindow *w = editor_focused_window();
  return scm_list_2(scm_from_int(w->screenrows), scm_from_int(w->screencols));
}

// ===== File I/O and filenames =====

/**
 * @brief Open a file or directory into the focused buffer.
 * @ingroup plugins
 * @note Scheme procedure: open-file! path
 * @param path_scm Scheme string path.
 * @return \c SCM_BOOL_T.
 */
SCM scmOpenFile(SCM path_scm) {
  char *path = scm_to_locale_string(path_scm);
  editorOpen(path);
  free(path);
  return SCM_BOOL_T;
}

/**
 * @brief Replace the focused buffer with a directory listing.
 * @ingroup plugins
 * @note Scheme procedure: open-directory-here! path
 * @param path_scm Scheme string directory path.
 * @return \c SCM_BOOL_T.
 */
SCM scmOpenDirectoryHere(SCM path_scm) {
  char *path = scm_to_locale_string(path_scm);
  editorOpenDirectoryHere(path);
  free(path);
  return SCM_BOOL_T;
}

/**
 * @brief Test whether a path names a directory.
 * @ingroup plugins
 * @note Scheme procedure: path-directory? path
 * @param path_scm Scheme string path.
 * @return Scheme boolean.
 */
SCM scmPathDirectory(SCM path_scm) {
  char *path = scm_to_locale_string(path_scm);
  struct stat s;
  int is_dir = path != NULL && stat(path, &s) == 0 && S_ISDIR(s.st_mode);
  free(path);
  return scm_from_bool(is_dir);
}

/**
 * @brief Test whether the focused buffer is a directory listing.
 * @ingroup plugins
 * @note Scheme procedure: buffer-directory?
 * @return Scheme boolean.
 */
SCM scmBufferDirectory(void) {
  return scm_from_bool(editor_current_buffer()->directory != 0);
}

/**
 * @brief Test whether the focused buffer is the Guile REPL.
 * @ingroup plugins
 * @note Scheme procedure: buffer-repl?
 * @return Scheme boolean.
 */
SCM scmBufferRepl(void) {
  return scm_from_bool(editor_current_buffer()->repl != 0);
}

/**
 * @brief Test whether any pane currently shows the Guile REPL.
 * @ingroup plugins
 * @note Scheme procedure: repl-visible?
 * @return Scheme boolean.
 */
SCM scmReplVisible(void) {
  int idx = editor_find_repl_buffer();
  if (idx < 0) {
    return SCM_BOOL_F;
  }
  return scm_from_bool(editor_window_showing_buffer(idx) >= 0);
}

/**
 * @brief Return the focused pane's buffer index.
 * @ingroup plugins
 * @note Scheme procedure: focused-buffer-index
 * @return Scheme integer buffer index.
 */
SCM scmFocusedBufferIndex(void) {
  if (E.nwindows <= 0) {
    return scm_from_int(-1);
  }
  return scm_from_int(editor_focused_window()->buffer_idx);
}

/**
 * @brief Show a loaded buffer in the focused pane.
 * @ingroup plugins
 * @note Scheme procedure: show-buffer! index
 * @param idx_scm Scheme integer buffer index.
 * @return \c SCM_BOOL_T.
 */
SCM scmShowBuffer(SCM idx_scm) {
  editor_show_buffer(scm_to_int(idx_scm));
  return SCM_BOOL_T;
}

/**
 * @brief Return the buffer index REPL forms evaluate against.
 * @ingroup plugins
 * @note Scheme procedure: repl-source-index
 * @return Scheme integer buffer index, or -1 if none is recorded.
 */
SCM scmReplSourceIndex(void) {
  if (E.repl_source_idx < 0 || E.repl_source_idx >= E.buffer_count ||
      E.buffers[E.repl_source_idx].repl) {
    return scm_from_int(-1);
  }
  return scm_from_int(E.repl_source_idx);
}

/**
 * @brief Return the loaded Guile REPL buffer index.
 * @ingroup plugins
 * @note Scheme procedure: repl-buffer-index
 * @return Scheme integer buffer index, or \c SCM_BOOL_F if none is loaded.
 */
SCM scmReplBufferIndex(void) {
  int idx = editor_find_repl_buffer();
  if (idx < 0) {
    return SCM_BOOL_F;
  }
  return scm_from_int(idx);
}

/**
 * @brief Record the start of the editable REPL input region.
 * @ingroup plugins
 * @note Scheme procedure: set-repl-input-start! col row
 * @return \c SCM_BOOL_T.
 */
SCM scmSetReplInputStart(SCM col_scm, SCM row_scm) {
  struct editorBuffer *b = editor_current_buffer();
  if (b->repl) {
    b->repl_input_col = scm_to_int(col_scm);
    b->repl_input_row = scm_to_int(row_scm);
  }
  return SCM_BOOL_T;
}

/**
 * @brief Return the start of the editable REPL input region.
 * @ingroup plugins
 * @note Scheme procedure: repl-input-start
 * @return Scheme list (col row).
 */
SCM scmReplInputStart(void) {
  struct editorBuffer *b = editor_current_buffer();
  return scm_list_2(scm_from_int(b->repl_input_col), scm_from_int(b->repl_input_row));
}

/**
 * @brief Save the current buffer to disk.
 * @ingroup plugins
 * @note Scheme procedure: save-file!
 * @return \c SCM_BOOL_T.
 */
SCM scmSaveFile(void) {
  editorSave();
  return SCM_BOOL_T;
}

/**
 * @brief Get the current filename, if any.
 * @ingroup plugins
 * @note Scheme procedure: get-filename
 * @return Scheme string filename, or \c SCM_BOOL_F if unnamed.
 */
SCM scmGetFilename(void) {
  struct editorBuffer *b = editor_current_buffer();
  if (b->filename == NULL) {
    return SCM_BOOL_F;
  }
  return scm_from_locale_string(b->filename);
}

/**
 * @brief Set the current filename and reselect syntax highlighting.
 * @ingroup plugins
 * @note Scheme procedure: set-filename! path
 * @param path_scm Scheme string path.
 * @return \c SCM_BOOL_T.
 */
SCM scmSetFilename(SCM path_scm) {
  struct editorBuffer *b = editor_current_buffer();
  char *path = scm_to_locale_string(path_scm);
  if (b->filename) {
    free(b->filename);
  }
  b->filename = strdup(path);
  editorSelectSyntaxHighlight(b);
  free(path);
  return SCM_BOOL_T;
}

// ===== Prompts and UI =====

/**
 * @brief Prompt the user and return their input.
 * @ingroup plugins
 * @note Scheme procedure: prompt message
 * @param msg_scm Scheme string prompt message (printf-style not supported).
 * @return Scheme string response, or \c SCM_BOOL_F on cancel.
 */
SCM scmPrompt(SCM msg_scm) {
  char *msg = scm_to_locale_string(msg_scm);
  char *resp = editorPrompt(msg, NULL);
  free(msg);
  if (resp == NULL) return SCM_BOOL_F;
  SCM out = scm_from_locale_string(resp);
  free(resp);
  return out;
}

/**
 * @brief Force a screen refresh.
 * @ingroup plugins
 * @note Scheme procedure: refresh-screen!
 * @return \c SCM_BOOL_T.
 */
SCM scmRefreshScreen(void) {
  editorRefreshScreen();
  return SCM_BOOL_T;
}

// ===== Search (non-interactive) =====

/**
 * @brief Search forward for a substring and jump to the next match.
 * @ingroup plugins
 * @note Scheme procedure: search-forward! query
 * @param query_scm Scheme string to search for.
 * @return Pair (y . x) of the match position, or \c SCM_BOOL_F if not found.
 */
SCM scmSearchForward(SCM query_scm) {
  struct editorBuffer *b = editor_current_buffer();
  char *query = scm_to_locale_string(query_scm);
  if (!query || query[0] == '\0') {
    if (query) {
      free(query);
    }
    return SCM_BOOL_F;
  }
  int start = b->cy;
  int current = start;
  for (int i = 0; i < b->numrows; i++) {
    current++;
    if (current >= b->numrows) {
      current = 0;
    }
    erow *row = &b->row[current];
    if (!row->render) {
      editorUpdateRow(b, row);
    }
    char *match = strstr(row->render, query);
    if (match) {
      b->cy = current;
      b->cx = editorRowRxToCx(row, (int)(match - row->render));
      b->rowoff = b->numrows;
      SCM result = scm_list_2(scm_from_int(b->cy), scm_from_int(b->cx));
      free(query);
      return result;
    }
  }
  free(query);
  return SCM_BOOL_F;
}

// ===== Syntax highlighting =====

/**
 * @brief Select syntax based on a filename, without opening the file.
 * @ingroup plugins
 * @note Scheme procedure: select-syntax-for-filename! path
 * @param path_scm Scheme string path whose extension drives syntax.
 * @return \c SCM_BOOL_T.
 */
SCM scmSelectSyntaxForFilename(SCM path_scm) {
  struct editorBuffer *b = editor_current_buffer();
  char *path = scm_to_locale_string(path_scm);
  char *old = b->filename ? strdup(b->filename) : NULL;
  if (b->filename) {
    free(b->filename);
  }
  b->filename = strdup(path);
  editorSelectSyntaxHighlight(b);
  if (old) {
    free(old);
  }
  free(path);
  return SCM_BOOL_T;
}

/**
 * @brief Get the current filetype name from syntax highlighting.
 * @ingroup plugins
 * @note Scheme procedure: get-filetype
 * @return Scheme string filetype, or \c SCM_BOOL_F if none.
 */
SCM scmGetFiletype(void) {
  struct editorBuffer *b = editor_current_buffer();
  if (b->syntax == NULL || b->syntax->filetype == NULL) {
    return SCM_BOOL_F;
  }
  return scm_from_locale_string(b->syntax->filetype);
}

static SCM comment_marker_or_false(const char *marker) {
  if (marker == NULL || marker[0] == '\0') {
    return SCM_BOOL_F;
  }
  return scm_from_locale_string(marker);
}

/**
 * @brief Return the focused buffer's comment markers.
 * @ingroup plugins
 * @note Scheme procedure: get-comment-markers
 * @return List of line, block-start, and block-end markers, using \c #f for a missing marker, or \c #f when no syntax is active.
 */
SCM scmGetCommentMarkers(void) {
  struct editorBuffer *b = editor_current_buffer();
  if (b->syntax == NULL) {
    return SCM_BOOL_F;
  }
  return scm_list_3(comment_marker_or_false(b->syntax->singleline_comment_start),
                    comment_marker_or_false(b->syntax->multiline_comment_start),
                    comment_marker_or_false(b->syntax->multiline_comment_end));
}

/**
 * @brief Return how many editor panes are open.
 * @ingroup plugins
 * @note Scheme procedure: window-count
 * @return Scheme integer, 1 or 2.
 */
SCM scmWindowCount(void) {
  return scm_from_int(E.nwindows);
}

/**
 * @brief Record filename match patterns while discovering a syntax plugin.
 * @ingroup plugins
 * @note Scheme procedure: syntax-plugin-matches match-list
 * @param match_list Scheme list of filename patterns.
 * @return Unspecified value.
 */
SCM scmSyntaxPluginMatches(SCM match_list) {
  if (discovering_plugin == NULL) {
    return SCM_UNSPECIFIED;
  }
  free_strv(discovering_plugin->matches);
  discovering_plugin->matches = scm_string_list_to_strv(match_list, 0);
  return SCM_UNSPECIFIED;
}

/**
 * @brief Register or replace a language highlighting definition.
 * @ingroup plugins
 * @note Scheme procedure: register-syntax! spec
 * @param spec Scheme alist with name, match, keywords, types, comments, and flags.
 * @return \c SCM_BOOL_T on success, \c SCM_BOOL_F on failure.
 */
SCM scmRegisterSyntax(SCM spec) {
  if (!scm_is_true(scm_list_p(spec))) {
    return SCM_BOOL_F;
  }

  SCM name_scm = scm_assq_ref(spec, scm_from_utf8_symbol("name"));
  char *filetype = dup_scm_string(name_scm);
  if (filetype == NULL) {
    return SCM_BOOL_F;
  }

  char **filematch =
      scm_string_list_to_strv(scm_assq_ref(spec, scm_from_utf8_symbol("match")),
                              0);
  char **keywords = scm_string_list_to_strv(
      scm_assq_ref(spec, scm_from_utf8_symbol("keywords")), 0);
  char **types = scm_string_list_to_strv(
      scm_assq_ref(spec, scm_from_utf8_symbol("types")), 1);
  if (filematch == NULL || keywords == NULL || types == NULL) {
    free(filetype);
    free_strv(filematch);
    free_strv(keywords);
    free_strv(types);
    return SCM_BOOL_F;
  }

  int kw_count = 0;
  while (keywords[kw_count] != NULL) {
    kw_count++;
  }
  int type_count = 0;
  while (types[type_count] != NULL) {
    type_count++;
  }
  char **combined =
      malloc(((size_t)kw_count + (size_t)type_count + 1) * sizeof(char *));
  if (combined == NULL) {
    free(filetype);
    free_strv(filematch);
    free_strv(keywords);
    free_strv(types);
    return SCM_BOOL_F;
  }
  int n = 0;
  for (int i = 0; i < kw_count; i++) {
    combined[n++] = keywords[i];
  }
  for (int i = 0; i < type_count; i++) {
    combined[n++] = types[i];
  }
  combined[n] = NULL;
  free(keywords);
  free(types);

  char *line_comment =
      dup_scm_string(scm_assq_ref(spec, scm_from_utf8_symbol("line-comment")));
  char *block_start = dup_scm_string(
      scm_assq_ref(spec, scm_from_utf8_symbol("block-comment-start")));
  char *block_end = dup_scm_string(
      scm_assq_ref(spec, scm_from_utf8_symbol("block-comment-end")));

  int flags = 0;
  if (scm_is_true(
          scm_assq_ref(spec, scm_from_utf8_symbol("highlight-numbers")))) {
    flags |= HL_HIGHLIGHT_NUMBERS;
  }
  if (scm_is_true(
          scm_assq_ref(spec, scm_from_utf8_symbol("highlight-strings")))) {
    flags |= HL_HIGHLIGHT_STRINGS;
  }

  struct editorSyntax *registered =
      editorSyntaxRegister(filetype, filematch, combined, line_comment,
                           block_start, block_end, flags);
  if (registered == NULL) {
    return SCM_BOOL_F;
  }
  editorSyntaxRehighlightAll();
  return SCM_BOOL_T;
}

/**
 * @brief List registered syntax filetype names.
 * @ingroup plugins
 * @note Scheme procedure: list-syntax
 * @return Scheme list of filetype strings.
 */
SCM scmListSyntax(void) {
  SCM list = SCM_EOL;
  for (int i = editorSyntaxCount() - 1; i >= 0; i--) {
    const char *name = editorSyntaxFiletype(i);
    if (name != NULL) {
      list = scm_cons(scm_from_locale_string(name), list);
    }
  }
  return list;
}

// ===== Color themes =====

static char *scm_to_name(SCM value) {
  if (scm_is_symbol(value)) {
    SCM str = scm_symbol_to_string(value);
    return scm_to_locale_string(str);
  }
  if (scm_is_string(value)) {
    return scm_to_locale_string(value);
  }
  return NULL;
}

static int theme_class_from_name(const char *name) {
  if (name == NULL) {
    return -1;
  }
  if (strcmp(name, "normal") == 0) {
    return HL_NORMAL;
  }
  if (strcmp(name, "comment") == 0) {
    return HL_COMMENT;
  }
  if (strcmp(name, "multiline-comment") == 0) {
    return HL_MLCOMMENT;
  }
  if (strcmp(name, "keyword") == 0) {
    return HL_KEYWORD1;
  }
  if (strcmp(name, "type") == 0) {
    return HL_KEYWORD2;
  }
  if (strcmp(name, "string") == 0) {
    return HL_STRING;
  }
  if (strcmp(name, "number") == 0) {
    return HL_NUMBER;
  }
  if (strcmp(name, "match") == 0) {
    return HL_MATCH;
  }
  if (strcmp(name, "directory") == 0) {
    return HL_DIRECTORY;
  }
  return -1;
}

static int theme_named_color(const char *name, int *out) {
  static const char *base[] = {"black", "red",     "green", "yellow",
                               "blue",  "magenta", "cyan",  "white"};
  if (name == NULL || out == NULL) {
    return 0;
  }
  if (strcmp(name, "default") == 0) {
    *out = THEME_COLOR_DEFAULT;
    return 1;
  }
  for (int i = 0; i < 8; i++) {
    if (strcmp(name, base[i]) == 0) {
      *out = i;
      return 1;
    }
  }
  if (strncmp(name, "bright-", 7) == 0) {
    for (int i = 0; i < 8; i++) {
      if (strcmp(name + 7, base[i]) == 0) {
        *out = 8 + i;
        return 1;
      }
    }
  }
  return 0;
}

static int theme_color_from_scm(SCM value, int *out) {
  if (scm_is_integer(value)) {
    int color = scm_to_int(value);
    if (color < 0 || color > 255) {
      return 0;
    }
    *out = color;
    return 1;
  }
  char *name = scm_to_name(value);
  int ok = theme_named_color(name, out);
  free(name);
  return ok;
}

/**
 * @brief Register or replace a named color theme.
 * @ingroup plugins
 * @note Scheme procedure: register-theme! spec
 * @param spec Scheme alist with name, colors, and optional background.
 * @return \c SCM_BOOL_T on success, \c SCM_BOOL_F on failure.
 */
SCM scmRegisterTheme(SCM spec) {
  if (!scm_is_true(scm_list_p(spec))) {
    return SCM_BOOL_F;
  }

  char *name = dup_scm_string(scm_assq_ref(spec, scm_from_utf8_symbol("name")));
  if (name == NULL) {
    return SCM_BOOL_F;
  }

  int colors[THEME_CLASS_COUNT];
  int assigned[THEME_CLASS_COUNT];
  for (int i = 0; i < THEME_CLASS_COUNT; i++) {
    colors[i] = THEME_COLOR_DEFAULT;
    assigned[i] = 0;
  }

  SCM colors_scm = scm_assq_ref(spec, scm_from_utf8_symbol("colors"));
  if (!scm_is_false(colors_scm) && !scm_is_eq(colors_scm, SCM_UNDEFINED)) {
    if (!scm_is_true(scm_list_p(colors_scm))) {
      free(name);
      return SCM_BOOL_F;
    }
    for (SCM rest = colors_scm; !scm_is_null(rest); rest = scm_cdr(rest)) {
      SCM pair = scm_car(rest);
      if (!scm_is_pair(pair)) {
        free(name);
        return SCM_BOOL_F;
      }
      char *class_name = scm_to_name(scm_car(pair));
      int hl = theme_class_from_name(class_name);
      free(class_name);
      int color = THEME_COLOR_DEFAULT;
      if (hl < 0 || !theme_color_from_scm(scm_cdr(pair), &color)) {
        free(name);
        return SCM_BOOL_F;
      }
      colors[hl] = color;
      assigned[hl] = 1;
    }
  }

  if (!assigned[HL_MLCOMMENT]) {
    colors[HL_MLCOMMENT] = colors[HL_COMMENT];
  }

  int background = THEME_COLOR_DEFAULT;
  SCM background_scm = scm_assq_ref(spec, scm_from_utf8_symbol("background"));
  if (!scm_is_false(background_scm) && !scm_is_eq(background_scm, SCM_UNDEFINED)) {
    if (!theme_color_from_scm(background_scm, &background)) {
      free(name);
      return SCM_BOOL_F;
    }
  }

  if (editorThemeRegister(name, colors, background) != 0) {
    return SCM_BOOL_F;
  }
  return SCM_BOOL_T;
}

/**
 * @brief Activate a registered color theme by name.
 * @ingroup plugins
 * @note Scheme procedure: set-theme! name
 * @param name_scm Scheme string theme name.
 * @return \c SCM_BOOL_T on success, \c SCM_BOOL_F if the theme is unknown.
 */
SCM scmSetTheme(SCM name_scm) {
  char *name = dup_scm_string(name_scm);
  if (name == NULL) {
    return SCM_BOOL_F;
  }
  int ok = editorThemeActivate(name) == 0;
  free(name);
  return ok ? SCM_BOOL_T : SCM_BOOL_F;
}

/**
 * @brief List registered theme names.
 * @ingroup plugins
 * @note Scheme procedure: list-themes
 * @return Scheme list of theme name strings.
 */
SCM scmListThemes(void) {
  SCM list = SCM_EOL;
  for (int i = editorThemeCount() - 1; i >= 0; i--) {
    const char *name = editorThemeName(i);
    if (name != NULL) {
      list = scm_cons(scm_from_locale_string(name), list);
    }
  }
  return list;
}

// ===== Keymap management =====

/**
 * @brief Remove a key binding.
 * @ingroup plugins
 * @note Scheme procedure: unbind-key key-spec
 * @param keySpec Scheme string key specification (e.g., "C-x", "a").
 * @return \c SCM_BOOL_T.
 */
SCM scmUnbindKey(SCM keySpec) {
  char *spec = scm_to_locale_string(keySpec);
  unsigned char code = 0;
  if (!parse_keyspec(spec, &code)) { free(spec); return SCM_BOOL_F; }
  if (scm_is_true(key_bindings[code])) {
    scm_gc_unprotect_object(key_bindings[code]);
  }
  key_bindings[code] = SCM_BOOL_F;
  if (key_specs[code]) { free(key_specs[code]); key_specs[code] = NULL; }
  free(spec);
  return SCM_BOOL_T;
}

/**
 * @brief List all key bindings.
 * @ingroup plugins
 * @note Scheme procedure: list-bindings
 * @return Scheme list of pairs (key . procedure).
 */
SCM scmListBindings(void) {
  SCM list = SCM_EOL;
  for (int i = 255; i >= 0; i--) {
    if (scm_is_true(key_bindings[i])) {
      SCM key = key_specs[i] ? scm_from_locale_string(key_specs[i]) : scm_from_int(i);
      SCM pair = scm_cons(key, key_bindings[i]);
      list = scm_cons(pair, list);
    }
  }
  return list;
}

// ===== Dirty state =====

/**
 * @brief Check whether the current buffer has unsaved changes.
 * @ingroup plugins
 * @note Scheme procedure: buffer-dirty?
 * @return Scheme boolean.
 */
SCM scmBufferDirty(void) {
  return scm_from_bool(editor_current_buffer()->dirty != 0);
}

/**
 * @brief Mark the current buffer dirty/clean.
 * @ingroup plugins
 * @note Scheme procedure: set-buffer-dirty! bool
 * @param bool_scm Scheme boolean.
 * @return \c SCM_BOOL_T.
 */
SCM scmSetBufferDirty(SCM bool_scm) {
  struct editorBuffer *b = editor_current_buffer();
  if (b->repl) {
    b->dirty = 0;
  } else {
    b->dirty = scm_is_true(bool_scm) ? 1 : 0;
  }
  return SCM_BOOL_T;
}

// ===== Templates (simple wrapper) =====

/**
 * @brief Clone a template into the current buffer (interactive selection).
 * @ingroup plugins
 * @note Scheme procedure: clone-template!
 * @return \c SCM_BOOL_T.
 */
SCM scmCloneTemplate(void) {
  editorCloneTemplate();
  return SCM_BOOL_T;
}

static int template_index_by_name(const char *name) {
  for (int i = 0; i < template_count; i++) {
    if (strcmp(templates[i].name, name) == 0) {
      return i;
    }
  }
  return -1;
}

/**
 * @brief Register or replace a template definition.
 * @ingroup plugins
 * @note Scheme procedure: register-template! spec
 * @param spec Scheme alist with name, key, and either path or generator.
 * @return \c SCM_BOOL_T on success, \c SCM_BOOL_F on failure.
 */
SCM scmRegisterTemplate(SCM spec) {
  if (!scm_is_true(scm_list_p(spec))) {
    return SCM_BOOL_F;
  }
  char *name = dup_scm_string(scm_assq_ref(spec, scm_from_utf8_symbol("name")));
  char *key = dup_scm_string(scm_assq_ref(spec, scm_from_utf8_symbol("key")));
  SCM path_scm = scm_assq_ref(spec, scm_from_utf8_symbol("path"));
  SCM generator = scm_assq_ref(spec, scm_from_utf8_symbol("generator"));
  char *path = dup_scm_string(path_scm);
  int has_generator = scm_is_true(generator) && scm_is_true(scm_procedure_p(generator));
  if (name == NULL || key == NULL || key[0] == '\0' || (path == NULL && !has_generator)) {
    free(name);
    free(key);
    free(path);
    return SCM_BOOL_F;
  }

  int idx = template_index_by_name(name);
  if (idx < 0) {
    if (template_count == template_cap) {
      int next_cap = template_cap == 0 ? 4 : template_cap * 2;
      struct template_entry *grown = realloc(templates, (size_t)next_cap * sizeof(*grown));
      if (grown == NULL) {
        free(name);
        free(key);
        free(path);
        return SCM_BOOL_F;
      }
      templates = grown;
      template_cap = next_cap;
    }
    idx = template_count++;
    templates[idx].name = NULL;
    templates[idx].key = NULL;
    templates[idx].path = NULL;
    templates[idx].generator = SCM_BOOL_F;
  } else {
    free(templates[idx].name);
    free(templates[idx].key);
    free(templates[idx].path);
    if (scm_is_true(templates[idx].generator)) {
      scm_gc_unprotect_object(templates[idx].generator);
    }
  }

  templates[idx].name = name;
  templates[idx].key = key;
  templates[idx].path = path;
  templates[idx].generator = has_generator ? generator : SCM_BOOL_F;
  if (has_generator) {
    scm_gc_protect_object(templates[idx].generator);
  }
  return SCM_BOOL_T;
}

static void insert_template_text(struct editorBuffer *b, const char *text) {
  const char *start = text;
  while (start != NULL) {
    const char *nl = strchr(start, '\n');
    size_t len = nl == NULL ? strlen(start) : (size_t)(nl - start);
    if (len > 0 && start[len - 1] == '\r') {
      len--;
    }
    editorInsertRow(b, b->numrows, (char *)start, len);
    if (nl == NULL) {
      break;
    }
    start = nl + 1;
    if (*start == '\0') {
      break;
    }
  }
}

static int insert_template_file(struct editorBuffer *b, const char *path) {
  FILE *fp = fopen(path, "r");
  if (fp == NULL) {
    return 0;
  }
  char *line = NULL;
  size_t linecap = 0;
  ssize_t linelen;
  while ((linelen = getline(&line, &linecap, fp)) != -1) {
    while (linelen > 0 && (line[linelen - 1] == '\n' || line[linelen - 1] == '\r')) {
      linelen--;
    }
    editorInsertRow(b, b->numrows, line, (size_t)linelen);
  }
  free(line);
  fclose(fp);
  return 1;
}

/**
 * @brief Prompt for a registered template and insert it into the focused buffer.
 * @ingroup plugins
 */
void editorCloneTemplate(void) {
  struct editorBuffer *b = editor_current_buffer();
  if (template_count <= 0) {
    editorSetStatusMessage("No templates registered");
    return;
  }

  size_t prompt_len = strlen("Select Template: ") + 4;
  for (int i = 0; i < template_count; i++) {
    prompt_len += strlen(templates[i].key) + strlen(templates[i].name) + 8;
  }
  char *prompt = malloc(prompt_len);
  if (prompt == NULL) {
    editorSetStatusMessage("Out of memory");
    return;
  }
  strcpy(prompt, "Select Template:");
  for (int i = 0; i < template_count; i++) {
    strcat(prompt, " (");
    strcat(prompt, templates[i].key);
    strcat(prompt, ") ");
    strcat(prompt, templates[i].name);
    if (i + 1 < template_count) {
      strcat(prompt, " |");
    }
  }
  strcat(prompt, " %s");

  char *choice = editorPrompt(prompt, NULL);
  free(prompt);
  if (choice == NULL) {
    editorSetStatusMessage("Template selection cancelled");
    return;
  }

  int idx = -1;
  for (int i = 0; i < template_count; i++) {
    if (strcasecmp(choice, templates[i].key) == 0) {
      idx = i;
      break;
    }
  }
  free(choice);
  if (idx < 0) {
    editorSetStatusMessage("Template not found");
    return;
  }

  editorSetStatusMessage("Load %s template", templates[idx].name);
  if (scm_is_true(templates[idx].generator)) {
    SCM result = scm_call_0(templates[idx].generator);
    if (!scm_is_string(result)) {
      editorSetStatusMessage("Template generator did not return text");
      return;
    }
    char *text = scm_to_locale_string(result);
    insert_template_text(b, text);
    free(text);
  } else if (templates[idx].path == NULL || !insert_template_file(b, templates[idx].path)) {
    editorSetStatusMessage("Error opening template");
    return;
  }
  b->dirty = 0;
}

/**
 * @brief Split the content area vertically (side-by-side panes).
 * @ingroup plugins
 * @note Scheme procedure: split-vertical!
 * @return \c SCM_BOOL_T.
 */
SCM scmSplitVertical(void) {
  editor_split_vertical();
  return SCM_BOOL_T;
}

/**
 * @brief Split the content area horizontally (stacked panes).
 * @ingroup plugins
 * @note Scheme procedure: split-horizontal!
 * @return \c SCM_BOOL_T.
 */
SCM scmSplitHorizontal(void) {
  editor_split_horizontal();
  return SCM_BOOL_T;
}

/**
 * @brief Move focus to the next window (cycles).
 * @ingroup plugins
 * @note Scheme procedure: next-window!
 * @return \c SCM_BOOL_T.
 */
SCM scmNextWindow(void) {
  editor_next_window();
  return SCM_BOOL_T;
}

/**
 * @brief Move focus to the previous window (cycles).
 * @ingroup plugins
 * @note Scheme procedure: previous-window!
 * @return \c SCM_BOOL_T.
 */
SCM scmPreviousWindow(void) {
  editor_prev_window();
  return SCM_BOOL_T;
}

/**
 * @brief Close the focused pane when split. Open buffers stay loaded.
 * @ingroup plugins
 * @note Scheme procedure: close-window!
 * @return \c SCM_BOOL_T if a pane was closed, \c SCM_BOOL_F otherwise.
 */
SCM scmCloseWindow(void) {
  int r = editor_try_close_window();
  return scm_from_bool(r == 0);
}

/**
 * @brief Close the focused buffer and keep the window open.
 * @ingroup plugins
 * @note Scheme procedure: close-buffer!
 * @return \c SCM_BOOL_T if the buffer was closed, \c SCM_BOOL_F if it is dirty.
 */
SCM scmCloseBuffer(void) {
  if (editor_close_buffer()) {
    editorSetStatusMessage("Save the buffer before closing it");
    return SCM_BOOL_F;
  }
  return SCM_BOOL_T;
}

/**
 * @brief Show the next open buffer in the focused window.
 * @ingroup plugins
 * @note Scheme procedure: next-buffer!
 * @return \c SCM_BOOL_T.
 */
SCM scmNextBuffer(void) {
  editor_next_buffer();
  return SCM_BOOL_T;
}

/**
 * @brief Show the previous open buffer in the focused window.
 * @ingroup plugins
 * @note Scheme procedure: previous-buffer!
 * @return \c SCM_BOOL_T.
 */
SCM scmPreviousBuffer(void) {
  editor_prev_buffer();
  return SCM_BOOL_T;
}

/**
 * @brief Quit the editor, confirming first when a buffer is dirty.
 * @ingroup plugins
 * @note Scheme procedure: quit!
 * @return \c SCM_BOOL_T when quit is still pending confirmation.
 */
SCM scmQuit(void) {
  editorRequestQuit();
  return SCM_BOOL_T;
}

/**
 * @brief Prompt for a path and open it.
 * @ingroup plugins
 * @note Scheme procedure: open-prompt!
 * @return \c SCM_BOOL_T.
 */
SCM scmOpenPrompt(void) {
  editorOpen(NULL);
  return SCM_BOOL_T;
}

/**
 * @brief Start interactive forward search.
 * @ingroup plugins
 * @note Scheme procedure: find!
 * @return \c SCM_BOOL_T.
 */
SCM scmFind(void) {
  editorFind();
  return SCM_BOOL_T;
}

/**
 * @brief Insert the current timestamp at the cursor.
 * @ingroup plugins
 * @note Scheme procedure: insert-timestamp!
 * @return \c SCM_BOOL_T.
 */
SCM scmInsertTimestamp(void) {
  editorInsertTimestamp();
  return SCM_BOOL_T;
}

/**
 * @brief Delete the line under the cursor.
 * @ingroup plugins
 * @note Scheme procedure: delete-current-line!
 * @return \c SCM_BOOL_T.
 */
SCM scmDeleteCurrentLine(void) {
  editorDeleteCurrentLine();
  return SCM_BOOL_T;
}

/**
 * @brief Delete from the cursor to the end of the current line.
 * @ingroup plugins
 * @note Scheme procedure: delete-to-eol!
 * @return \c SCM_BOOL_T.
 */
SCM scmDeleteToEol(void) {
  editorDeleteToEol();
  return SCM_BOOL_T;
}

/**
 * @brief Move the cursor up by one screen.
 * @ingroup plugins
 * @note Scheme procedure: page-up!
 * @return \c SCM_BOOL_T.
 */
SCM scmPageUp(void) {
  editorPageUp();
  return SCM_BOOL_T;
}

/**
 * @brief Move the cursor down by one screen.
 * @ingroup plugins
 * @note Scheme procedure: page-down!
 * @return \c SCM_BOOL_T.
 */
SCM scmPageDown(void) {
  editorPageDown();
  return SCM_BOOL_T;
}

/**
 * @brief Move the cursor to the start of the current line.
 * @ingroup plugins
 * @note Scheme procedure: move-home!
 * @return \c SCM_BOOL_T.
 */
SCM scmMoveHome(void) {
  editorMoveHome();
  return SCM_BOOL_T;
}

/**
 * @brief Move the cursor to the end of the current line.
 * @ingroup plugins
 * @note Scheme procedure: move-end!
 * @return \c SCM_BOOL_T.
 */
SCM scmMoveEnd(void) {
  editorMoveEnd();
  return SCM_BOOL_T;
}

/**
 * @brief Open or focus the Guile REPL buffer.
 * @ingroup plugins
 * @note Scheme procedure: open-repl!
 * @return \c SCM_BOOL_T.
 */
SCM scmOpenRepl(void) {
  editorOpenRepl();
  return SCM_BOOL_T;
}

/**
 * @brief Focus a visible Guile REPL pane without creating a new split.
 * @ingroup plugins
 * @note Scheme procedure: focus-repl!
 * @return \c SCM_BOOL_T if a REPL pane was focused, otherwise \c SCM_BOOL_F.
 */
SCM scmFocusRepl(void) {
  int idx = editor_find_repl_buffer();
  int visible;
  if (idx < 0) {
    return SCM_BOOL_F;
  }
  visible = editor_window_showing_buffer(idx);
  if (visible < 0) {
    return SCM_BOOL_F;
  }
  E.focus = visible;
  return SCM_BOOL_T;
}

