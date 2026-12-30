/**
 * @file hooks.c
 * @brief Invokes user Scheme hooks around directory/file open and save (focused buffer).
 * @ingroup hooks
 */
#include <libguile.h>
#include <stdlib.h>
#include <string.h>

#include "ze.h"
#include "status.h"
#include "fileio.h"
#include "state.h"
#include "terminal.h"

/**
 * @brief Look up a required Scheme procedure by name.
 * @ingroup hooks
 *
 * Aborts with editorFatal() when @p name is unbound or is not a procedure.
 *
 * @param[in] name Scheme binding name.
 * @return The bound procedure.
 */
static SCM lookupHookProc(const char *name) {
  SCM symbol = scm_from_utf8_symbol(name);
  SCM var = scm_module_variable(scm_current_module(), symbol);
  if (scm_is_false(var) || scm_is_false(scm_variable_bound_p(var))) {
    editorFatal("missing Scheme procedure %s; define it in ~/.ze/zerc.scm", name);
  }
  SCM proc = scm_variable_ref(var);
  if (scm_is_false(scm_procedure_p(proc))) {
    editorFatal("%s is not a procedure; fix ~/.ze/zerc.scm", name);
  }
  return proc;
}

/**
 * @brief Invoke the Scheme @c preDirOpenHook with the directory path.
 * @ingroup hooks
 */
void preDirOpenHook(void) {
  struct editorBuffer *b = editor_current_buffer();
  SCM preDirOpenHook;
  SCM results_scm;
  char* results;
  preDirOpenHook = lookupHookProc("preDirOpenHook");
  results_scm = scm_call_1(preDirOpenHook, scm_from_locale_string(b->filename));
  results = scm_to_locale_string(results_scm);
  editorSetStatusMessage(results);
  free(results);
}

/**
 * @brief Invoke the Scheme @c postDirOpenHook with the file count.
 * @ingroup hooks
 */
void postDirOpenHook(int num_files) {
  SCM postDirOpenHook;
  SCM results_scm;
  char *results;
  postDirOpenHook = lookupHookProc("postDirOpenHook");
  results_scm = scm_call_1(postDirOpenHook, scm_from_int(num_files));
  results = scm_to_locale_string(results_scm);
  editorSetStatusMessage(results);
  free(results);
}

/**
 * @brief Invoke the Scheme @c preFileOpenHook with the filename.
 * @ingroup hooks
 */
void preFileOpenHook(void) {
  struct editorBuffer *b = editor_current_buffer();
  SCM preFileOpenHook;
  SCM results_scm;
  char *results;
  preFileOpenHook = lookupHookProc("preFileOpenHook");
  results_scm = scm_call_1(preFileOpenHook, scm_from_locale_string(b->filename));
  results = scm_to_locale_string(results_scm);
  editorSetStatusMessage(results);
  free(results);
}

/**
 * @brief Invoke the Scheme @c postFileOpenHook with current buffer contents.
 * @ingroup hooks
 */
void postFileOpenHook(void) {
  struct editorBuffer *b = editor_current_buffer();
  SCM postFileOpenHook;
  SCM results_scm;
  char* results;
  int len;
  char *contents = editorRowsToString(b, &len);
  postFileOpenHook = lookupHookProc("postFileOpenHook");
  results_scm = scm_call_1(postFileOpenHook, scm_from_locale_string(contents ? contents : ""));
  free(contents);
  results = scm_to_locale_string(results_scm);
  editorSetStatusMessage(results);
  free(results);
}

/**
 * @brief Invoke the Scheme @c preSaveHook with current buffer contents.
 * @ingroup hooks
 */
void editorPreSaveHook(void) {
  struct editorBuffer *b = editor_current_buffer();
  SCM preSaveHook;
  SCM results_scm;
  char* results;
  int len;
  char *contents = editorRowsToString(b, &len);
  preSaveHook = lookupHookProc("preSaveHook");
  results_scm = scm_call_1(preSaveHook, scm_from_locale_string(contents ? contents : ""));
  free(contents);
  results = scm_to_locale_string(results_scm);
  editorSetStatusMessage(results);
  free(results);
}

/**
 * @brief Invoke the Scheme @c postSaveHook with current buffer contents.
 * @ingroup hooks
 */
void editorPostSaveHook(void) {
  struct editorBuffer *b = editor_current_buffer();
  SCM postSaveHook;
  SCM results_scm;
  char* results;
  int len;
  char *contents = editorRowsToString(b, &len);
  postSaveHook = lookupHookProc("postSaveHook");
  results_scm = scm_call_1(postSaveHook, scm_from_locale_string(contents ? contents : ""));
  free(contents);
  results = scm_to_locale_string(results_scm);
  editorSetStatusMessage(results);
  free(results);
}

/**
 * @brief Abort startup unless every required hook is a bound Scheme procedure.
 * @ingroup hooks
 */
void hooksRequireConfigured(void) {
  lookupHookProc("preSaveHook");
  lookupHookProc("postSaveHook");
  lookupHookProc("preDirOpenHook");
  lookupHookProc("postDirOpenHook");
  lookupHookProc("preFileOpenHook");
  lookupHookProc("postFileOpenHook");
}
