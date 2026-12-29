/**
 * @file status.h
 * @brief Status/message bar helpers, Scheme presentation strings, and bindings.
 * @defgroup status Status bar
 * @ingroup core
 * @{
 */
#pragma once

#include "ze.h"
#include <libguile.h>

void editorSetStatusMessage(const char *fmt, ...);
SCM scmEditorSetStatusMessage(SCM message);

/**
 * @brief Fill left and right status-bar text from the Scheme formatter.
 *
 * Always sets @p left and @p right to newly allocated strings. The caller frees
 * both. A missing, failing, or malformed formatter yields empty strings.
 */
void editorStatusBarText(char **left, char **right);

/** Stored welcome line, or NULL when none is set. */
const char *editorWelcomeMessage(void);

/**
 * @brief Show the stored startup help if no earlier message was set.
 */
void editorShowStartupHelp(void);

/** Release the formatter, welcome text, and help text. */
void editorStatusShutdown(void);

SCM scmSetStatusFormatter(SCM proc);
SCM scmSetWelcomeMessage(SCM value);
SCM scmSetHelpMessage(SCM value);
SCM scmZeVersion(void);

/** @} */
