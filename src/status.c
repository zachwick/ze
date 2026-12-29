/**
 * @file status.c
 * @brief Transient message line and Scheme-owned status, welcome, and help text.
 * @ingroup status
 */
#include <ctype.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <libguile.h>

#include "ze.h"
#include "status.h"

extern struct editorConfig E;

static SCM status_formatter = SCM_BOOL_F;
static char *welcome_message = NULL;
static char *help_message = NULL;
static int status_formatting = 0;

/**
 * @brief Set the transient status message using printf-style formatting.
 * @ingroup status
 *
 * Formats into @c E.statusmsg and records the current time for display in the
 * message bar.
 *
 * @param[in] fmt printf-style format string.
 * @param[in] ... Format arguments.
 * @post Status message and timestamp are updated.
 * @sa editorDrawMessageBar()
 */
void editorSetStatusMessage(const char *fmt, ...) {
  va_list ap;
  va_start(ap, fmt);
  vsnprintf(E.statusmsg, sizeof(E.statusmsg), fmt, ap);
  va_end(ap);
  E.statusmsg_time = time(NULL);
}

/**
 * @brief Set the status message from a Scheme string.
 * @ingroup status
 *
 * Converts @p message to a C string, copies into @c E.statusmsg (clamped to
 * buffer size), and updates the timestamp.
 *
 * Ownership: the temporary C string is freed before return; @p message remains owned by Guile.
 *
 * @param[in] message Scheme string to display.
 * @post Status message and timestamp are updated.
 * @sa editorSetStatusMessage()
 */
SCM scmEditorSetStatusMessage(SCM message) {
  char *fmt = scm_to_locale_string(message);
  strncpy(E.statusmsg, fmt, sizeof(E.statusmsg) - 1);
  E.statusmsg[sizeof(E.statusmsg) - 1] = '\0';
  free(fmt);
  E.statusmsg_time = time(NULL);
  return SCM_BOOL_T;
}

static void sanitize_status_text(char *text) {
  if (text == NULL) {
    return;
  }
  for (unsigned char *p = (unsigned char *)text; *p != '\0'; p++) {
    if (iscntrl(*p)) {
      *p = ' ';
    }
  }
}

static char *dup_scheme_string(SCM value) {
  if (!scm_is_string(value)) {
    return NULL;
  }
  char *text = scm_to_locale_string(value);
  sanitize_status_text(text);
  return text;
}

static char *empty_string(void) {
  char *text = malloc(1);
  if (text != NULL) {
    text[0] = '\0';
  }
  return text;
}

static SCM catch_to_false(void *data, SCM tag, SCM throw_args) {
  (void)data;
  (void)tag;
  (void)throw_args;
  return SCM_BOOL_F;
}

static SCM call_thunk_body(void *data) {
  SCM proc = *(SCM *)data;
  return scm_call_0(proc);
}

static char *text_from_string_or_proc(SCM value) {
  if (scm_is_string(value)) {
    return dup_scheme_string(value);
  }
  if (!scm_is_true(scm_procedure_p(value))) {
    return NULL;
  }
  SCM result = scm_c_catch(SCM_BOOL_T, call_thunk_body, &value, catch_to_false,
                           NULL, NULL, NULL);
  return dup_scheme_string(result);
}

struct status_format_out {
  char *left;
  char *right;
  int ok;
};

static SCM format_status_body(void *data) {
  struct status_format_out *out = (struct status_format_out *)data;
  SCM result = scm_call_0(status_formatter);
  if (scm_is_string(result)) {
    out->left = dup_scheme_string(result);
    out->right = empty_string();
    out->ok = out->left != NULL && out->right != NULL;
    return SCM_BOOL_T;
  }
  if (scm_is_pair(result) && scm_is_string(scm_car(result)) &&
      scm_is_string(scm_cdr(result))) {
    out->left = dup_scheme_string(scm_car(result));
    out->right = dup_scheme_string(scm_cdr(result));
    out->ok = out->left != NULL && out->right != NULL;
    return SCM_BOOL_T;
  }
  return SCM_BOOL_F;
}

void editorStatusBarText(char **left, char **right) {
  *left = empty_string();
  *right = empty_string();
  if (*left == NULL || *right == NULL) {
    return;
  }
  if (status_formatting || !scm_is_true(status_formatter) ||
      !scm_is_true(scm_procedure_p(status_formatter))) {
    return;
  }

  struct status_format_out out = {NULL, NULL, 0};
  status_formatting = 1;
  scm_c_catch(SCM_BOOL_T, format_status_body, &out, catch_to_false, NULL, NULL,
              NULL);
  status_formatting = 0;

  if (out.ok) {
    free(*left);
    free(*right);
    *left = out.left;
    *right = out.right;
    return;
  }
  free(out.left);
  free(out.right);
}

const char *editorWelcomeMessage(void) {
  return welcome_message;
}

void editorShowStartupHelp(void) {
  if (E.statusmsg_time != 0) {
    return;
  }
  if (help_message != NULL && help_message[0] != '\0') {
    editorSetStatusMessage("%s", help_message);
  }
}

void editorStatusShutdown(void) {
  if (scm_is_true(status_formatter)) {
    scm_gc_unprotect_object(status_formatter);
    status_formatter = SCM_BOOL_F;
  }
  free(welcome_message);
  welcome_message = NULL;
  free(help_message);
  help_message = NULL;
  status_formatting = 0;
}

SCM scmSetStatusFormatter(SCM proc) {
  if (scm_is_false(proc)) {
    if (scm_is_true(status_formatter)) {
      scm_gc_unprotect_object(status_formatter);
    }
    status_formatter = SCM_BOOL_F;
    return SCM_BOOL_T;
  }
  if (!scm_is_true(scm_procedure_p(proc))) {
    return SCM_BOOL_F;
  }
  if (scm_is_true(status_formatter)) {
    scm_gc_unprotect_object(status_formatter);
  }
  status_formatter = proc;
  scm_gc_protect_object(proc);
  return SCM_BOOL_T;
}

SCM scmSetWelcomeMessage(SCM value) {
  if (scm_is_false(value)) {
    free(welcome_message);
    welcome_message = NULL;
    return SCM_BOOL_T;
  }
  char *text = text_from_string_or_proc(value);
  if (text == NULL) {
    return SCM_BOOL_F;
  }
  free(welcome_message);
  welcome_message = text;
  return SCM_BOOL_T;
}

SCM scmSetHelpMessage(SCM value) {
  if (scm_is_false(value)) {
    free(help_message);
    help_message = NULL;
    return SCM_BOOL_T;
  }
  char *text = text_from_string_or_proc(value);
  if (text == NULL) {
    return SCM_BOOL_F;
  }
  free(help_message);
  help_message = text;
  return SCM_BOOL_T;
}

SCM scmZeVersion(void) {
  return scm_from_locale_string(ZE_VERSION);
}
