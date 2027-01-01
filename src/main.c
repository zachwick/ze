/**
 * @file main.c
 * @brief Program entry point, Guile registration, and initEditor().
 */
#include <libguile.h>
#include <stdio.h>
#include <stdlib.h>

#include "ze.h"
#include "terminal.h"
#include "status.h"
#include "render.h"
#include "plugins.h"
#include "search.h"
#include "fileio.h"
#include "init.h"
#include "input.h"
#include "state.h"
#include "hooks.h"

extern struct editorConfig E;

/**
 * @brief Release buffers and key specs before leaving the editor.
 */
void editor_quit(void) {
  editor_shutdown();
  freeKeyBindings();
  freeTemplates();
}

/**
 * @brief Create one empty buffer and one full-size window; set terminal dimensions.
 * @ingroup init
 *
 * Queries the terminal size, initializes @c buffers[0], a single window, and
 * editor_layout_recompute(). Call after enableRawMode().
 *
 * @sa enableRawMode(), getWindowSize(), editor_layout_recompute()
 */
void initEditor(void) {
  if (getWindowSize(&E.term_rows, &E.term_cols) == -1) {
    die("getWindowSize");
  }
  E.screenrows = E.term_rows - 2;
  E.screencols = E.term_cols;
  E.statusmsg[0] = '\0';
  E.statusmsg_time = 0;

  editor_buffer_init(&E.buffers[0]);
  E.buffer_count = 1;
  E.nwindows = 1;
  E.focus = 0;
  E.split_axis = ZE_SPLIT_NONE;
  E.windows[0].buffer_idx = 0;
  E.repl_source_idx = -1;
  editor_layout_recompute();
}

/**
 * @brief Register the Scheme procedures available to config files and plugins.
 */
static void registerSchemeApi(void) {
  scm_c_define_gsubr("set-editor-status", 1, 0, 0, (scm_t_subr)&scmEditorSetStatusMessage);
  scm_c_define_gsubr("bind-key", 2, 0, 0, (scm_t_subr)&scmBindKey);
  scm_c_define_gsubr("bind-directory-key!", 2, 0, 0, (scm_t_subr)&scmBindDirectoryKey);
  scm_c_define_gsubr("bind-repl-key!", 2, 0, 0, (scm_t_subr)&scmBindReplKey);
  scm_c_define_gsubr("buffer->string", 0, 0, 0, (scm_t_subr)&scmBufferToString);
  scm_c_define_gsubr("buffer-line-count", 0, 0, 0, (scm_t_subr)&scmBufferLineCount);
  scm_c_define_gsubr("get-line", 1, 0, 0, (scm_t_subr)&scmGetLine);
  scm_c_define_gsubr("set-line!", 2, 0, 0, (scm_t_subr)&scmSetLine);
  scm_c_define_gsubr("insert-line!", 2, 0, 0, (scm_t_subr)&scmInsertLine);
  scm_c_define_gsubr("append-line!", 1, 0, 0, (scm_t_subr)&scmAppendLine);
  scm_c_define_gsubr("delete-line!", 1, 0, 0, (scm_t_subr)&scmDeleteLine);
  scm_c_define_gsubr("set-line-kind!", 2, 0, 0, (scm_t_subr)&scmSetLineKind);
  scm_c_define_gsubr("insert-text!", 1, 0, 0, (scm_t_subr)&scmInsertText);
  scm_c_define_gsubr("insert-char!", 1, 0, 0, (scm_t_subr)&scmInsertChar);
  scm_c_define_gsubr("insert-newline!", 0, 0, 0, (scm_t_subr)&scmInsertNewline);
  scm_c_define_gsubr("delete-char!", 0, 0, 0, (scm_t_subr)&scmDeleteChar);
  scm_c_define_gsubr("get-cursor", 0, 0, 0, (scm_t_subr)&scmGetCursor);
  scm_c_define_gsubr("set-cursor!", 2, 0, 0, (scm_t_subr)&scmSetCursor);
  scm_c_define_gsubr("move-cursor!", 1, 0, 0, (scm_t_subr)&scmMoveCursor);
  scm_c_define_gsubr("screen-size", 0, 0, 0, (scm_t_subr)&scmScreenSize);
  scm_c_define_gsubr("open-file!", 1, 0, 0, (scm_t_subr)&scmOpenFile);
  scm_c_define_gsubr("open-directory-here!", 1, 0, 0, (scm_t_subr)&scmOpenDirectoryHere);
  scm_c_define_gsubr("path-directory?", 1, 0, 0, (scm_t_subr)&scmPathDirectory);
  scm_c_define_gsubr("buffer-directory?", 0, 0, 0, (scm_t_subr)&scmBufferDirectory);
  scm_c_define_gsubr("buffer-repl?", 0, 0, 0, (scm_t_subr)&scmBufferRepl);
  scm_c_define_gsubr("repl-visible?", 0, 0, 0, (scm_t_subr)&scmReplVisible);
  scm_c_define_gsubr("set-repl-input-start!", 2, 0, 0, (scm_t_subr)&scmSetReplInputStart);
  scm_c_define_gsubr("repl-input-start", 0, 0, 0, (scm_t_subr)&scmReplInputStart);
  scm_c_define_gsubr("repl-eval", 1, 0, 0, (scm_t_subr)&scmReplEval);
  scm_c_define_gsubr("focused-buffer-index", 0, 0, 0, (scm_t_subr)&scmFocusedBufferIndex);
  scm_c_define_gsubr("show-buffer!", 1, 0, 0, (scm_t_subr)&scmShowBuffer);
  scm_c_define_gsubr("repl-source-index", 0, 0, 0, (scm_t_subr)&scmReplSourceIndex);
  scm_c_define_gsubr("repl-buffer-index", 0, 0, 0, (scm_t_subr)&scmReplBufferIndex);
  scm_c_define_gsubr("focus-repl!", 0, 0, 0, (scm_t_subr)&scmFocusRepl);
  scm_c_define_gsubr("save-file!", 0, 0, 0, (scm_t_subr)&scmSaveFile);
  scm_c_define_gsubr("get-filename", 0, 0, 0, (scm_t_subr)&scmGetFilename);
  scm_c_define_gsubr("set-filename!", 1, 0, 0, (scm_t_subr)&scmSetFilename);
  scm_c_define_gsubr("prompt", 1, 0, 0, (scm_t_subr)&scmPrompt);
  scm_c_define_gsubr("refresh-screen!", 0, 0, 0, (scm_t_subr)&scmRefreshScreen);
  scm_c_define_gsubr("search-forward!", 1, 0, 0, (scm_t_subr)&scmSearchForward);
  scm_c_define_gsubr("select-syntax-for-filename!", 1, 0, 0, (scm_t_subr)&scmSelectSyntaxForFilename);
  scm_c_define_gsubr("get-filetype", 0, 0, 0, (scm_t_subr)&scmGetFiletype);
  scm_c_define_gsubr("get-comment-markers", 0, 0, 0, (scm_t_subr)&scmGetCommentMarkers);
  scm_c_define_gsubr("window-count", 0, 0, 0, (scm_t_subr)&scmWindowCount);
  scm_c_define_gsubr("register-syntax!", 1, 0, 0, (scm_t_subr)&scmRegisterSyntax);
  scm_c_define_gsubr("syntax-plugin-matches", 1, 0, 0, (scm_t_subr)&scmSyntaxPluginMatches);
  scm_c_define_gsubr("list-syntax", 0, 0, 0, (scm_t_subr)&scmListSyntax);
  scm_c_define_gsubr("register-theme!", 1, 0, 0, (scm_t_subr)&scmRegisterTheme);
  scm_c_define_gsubr("set-theme!", 1, 0, 0, (scm_t_subr)&scmSetTheme);
  scm_c_define_gsubr("list-themes", 0, 0, 0, (scm_t_subr)&scmListThemes);
  scm_c_define_gsubr("set-status-formatter!", 1, 0, 0, (scm_t_subr)&scmSetStatusFormatter);
  scm_c_define_gsubr("set-welcome-message!", 1, 0, 0, (scm_t_subr)&scmSetWelcomeMessage);
  scm_c_define_gsubr("set-help-message!", 1, 0, 0, (scm_t_subr)&scmSetHelpMessage);
  scm_c_define_gsubr("ze-version", 0, 0, 0, (scm_t_subr)&scmZeVersion);
  scm_c_define_gsubr("unbind-key", 1, 0, 0, (scm_t_subr)&scmUnbindKey);
  scm_c_define_gsubr("list-bindings", 0, 0, 0, (scm_t_subr)&scmListBindings);
  scm_c_define_gsubr("buffer-dirty?", 0, 0, 0, (scm_t_subr)&scmBufferDirty);
  scm_c_define_gsubr("set-buffer-dirty!", 1, 0, 0, (scm_t_subr)&scmSetBufferDirty);
  scm_c_define_gsubr("clone-template!", 0, 0, 0, (scm_t_subr)&scmCloneTemplate);
  scm_c_define_gsubr("register-template!", 1, 0, 0, (scm_t_subr)&scmRegisterTemplate);
  scm_c_define_gsubr("split-vertical!", 0, 0, 0, (scm_t_subr)&scmSplitVertical);
  scm_c_define_gsubr("split-horizontal!", 0, 0, 0, (scm_t_subr)&scmSplitHorizontal);
  scm_c_define_gsubr("next-window!", 0, 0, 0, (scm_t_subr)&scmNextWindow);
  scm_c_define_gsubr("previous-window!", 0, 0, 0, (scm_t_subr)&scmPreviousWindow);
  scm_c_define_gsubr("close-window!", 0, 0, 0, (scm_t_subr)&scmCloseWindow);
  scm_c_define_gsubr("close-buffer!", 0, 0, 0, (scm_t_subr)&scmCloseBuffer);
  scm_c_define_gsubr("next-buffer!", 0, 0, 0, (scm_t_subr)&scmNextBuffer);
  scm_c_define_gsubr("previous-buffer!", 0, 0, 0, (scm_t_subr)&scmPreviousBuffer);
  scm_c_define_gsubr("quit!", 0, 0, 0, (scm_t_subr)&scmQuit);
  scm_c_define_gsubr("open-prompt!", 0, 0, 0, (scm_t_subr)&scmOpenPrompt);
  scm_c_define_gsubr("find!", 0, 0, 0, (scm_t_subr)&scmFind);
  scm_c_define_gsubr("insert-timestamp!", 0, 0, 0, (scm_t_subr)&scmInsertTimestamp);
  scm_c_define_gsubr("delete-current-line!", 0, 0, 0, (scm_t_subr)&scmDeleteCurrentLine);
  scm_c_define_gsubr("delete-to-eol!", 0, 0, 0, (scm_t_subr)&scmDeleteToEol);
  scm_c_define_gsubr("page-up!", 0, 0, 0, (scm_t_subr)&scmPageUp);
  scm_c_define_gsubr("page-down!", 0, 0, 0, (scm_t_subr)&scmPageDown);
  scm_c_define_gsubr("move-home!", 0, 0, 0, (scm_t_subr)&scmMoveHome);
  scm_c_define_gsubr("move-end!", 0, 0, 0, (scm_t_subr)&scmMoveEnd);
  scm_c_define_gsubr("open-repl!", 0, 0, 0, (scm_t_subr)&scmOpenRepl);
}

/**
 * @brief Start raw mode, Guile, plugins, optional file argv[1], main loop.
 */
int main(int argc, char *argv[]) {
  enableRawMode();
  initEditor();
  scm_init_guile();
  initKeyBindings();
  registerSchemeApi();
  loadKeymap();
  loadStatusPlugin();
  loadCommandsPlugin();
  loadThemePlugins();
  loadUserConfig();
  hooksRequireConfigured();
  scm_call_0(scm_variable_ref(scm_c_lookup("ze_config")));
  loadPlugins();
  loadTemplatePlugins();
  pluginsRequireRuntime();
  editorShowStartupHelp();
  if (argc >= 2) {
    editorOpen(argv[1]);
  }
  while (1) {
    editorRefreshScreen();
    editorProcessKeypress();
  }
  return EXIT_SUCCESS;
}
