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

/**
 * @brief Invoke the Scheme @c preDirOpenHook with the directory path.
 * @ingroup hooks
 */
void preDirOpenHook(void) {
  struct editorBuffer *b = editor_current_buffer();
  SCM preDirOpenHook;
  SCM results_scm;
  char* results;
  preDirOpenHook = scm_variable_ref(scm_c_lookup("preDirOpenHook"));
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
  postDirOpenHook = scm_variable_ref(scm_c_lookup("postDirOpenHook"));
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
  preFileOpenHook = scm_variable_ref(scm_c_lookup("preFileOpenHook"));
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
  postFileOpenHook = scm_variable_ref(scm_c_lookup("postFileOpenHook"));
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
  preSaveHook = scm_variable_ref(scm_c_lookup("preSaveHook"));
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
  postSaveHook = scm_variable_ref(scm_c_lookup("postSaveHook"));
  results_scm = scm_call_1(postSaveHook, scm_from_locale_string(contents ? contents : ""));
  free(contents);
  results = scm_to_locale_string(results_scm);
  editorSetStatusMessage(results);
  free(results);
}
