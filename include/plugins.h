/**
 * @file plugins.h
 * @brief Guile/Scheme plugin API and keybinding integration.
 * @defgroup plugins Plugins
 * @ingroup core
 * @{
 */
#pragma once

#include "ze.h"
#include <libguile.h>

void initKeyBindings(void);
void freeKeyBindings(void);
void loadKeymap(void);
void loadStatusPlugin(void);
void loadCommandsPlugin(void);
void loadThemePlugins(void);
void loadPlugins(void);
void loadTemplatePlugins(void);
/** Load ~/.ze/zerc.scm from $HOME and require ze_config. */
void loadUserConfig(void);
/** Abort startup if a required shipped plugin file is missing. */
void pluginsRequireRuntime(void);
void freeTemplates(void);
void pluginsFreeSyntaxIndex(void);
void pluginsEnsureSyntaxForFilename(const char *filename);
SCM scmBindKey(SCM keySpec, SCM proc);
SCM scmBindDirectoryKey(SCM keySpec, SCM proc);
SCM scmBindReplKey(SCM keySpec, SCM proc);
int pluginsHandleDirectoryKey(unsigned char code);
int pluginsHandleReplKey(unsigned char code);
int pluginsHandleGlobalKey(unsigned char code);
int pluginsHandleKey(unsigned char code);
void pluginsEnterDirectoryMode(void);
void pluginsEnterReplMode(void);
void editorExec(void);
/** Prompt for and clone a registered template into the focused buffer. */
void editorCloneTemplate(void);

/* Scheme bindings exposed to plugin authors */
SCM scmBufferToString(void);
SCM scmBufferLineCount(void);
SCM scmGetLine(SCM idx_scm);
SCM scmSetLine(SCM idx_scm, SCM str_scm);
SCM scmInsertLine(SCM idx_scm, SCM str_scm);
SCM scmAppendLine(SCM str_scm);
SCM scmDeleteLine(SCM idx_scm);
SCM scmSetLineKind(SCM idx_scm, SCM kind_scm);
SCM scmInsertText(SCM str_scm);
SCM scmInsertChar(SCM ch_scm);
SCM scmInsertNewline(void);
SCM scmDeleteChar(void);
SCM scmGetCursor(void);
SCM scmSetCursor(SCM x_scm, SCM y_scm);
SCM scmMoveCursor(SCM dir_scm);
SCM scmScreenSize(void);
SCM scmOpenFile(SCM path_scm);
SCM scmOpenDirectoryHere(SCM path_scm);
SCM scmPathDirectory(SCM path_scm);
SCM scmBufferDirectory(void);
SCM scmBufferRepl(void);
SCM scmReplVisible(void);
SCM scmSetReplInputStart(SCM col_scm, SCM row_scm);
SCM scmReplInputStart(void);
SCM scmReplEval(SCM code_scm);
SCM scmFocusedBufferIndex(void);
SCM scmShowBuffer(SCM idx_scm);
SCM scmReplSourceIndex(void);
SCM scmReplBufferIndex(void);
SCM scmSaveFile(void);
SCM scmGetFilename(void);
SCM scmSetFilename(SCM path_scm);
SCM scmPrompt(SCM msg_scm);
SCM scmRefreshScreen(void);
SCM scmSearchForward(SCM query_scm);
SCM scmSelectSyntaxForFilename(SCM path_scm);
SCM scmGetFiletype(void);
SCM scmGetCommentMarkers(void);
SCM scmWindowCount(void);
SCM scmRegisterSyntax(SCM spec);
SCM scmSyntaxPluginMatches(SCM match_list);
SCM scmListSyntax(void);
SCM scmRegisterTheme(SCM spec);
SCM scmSetTheme(SCM name_scm);
SCM scmListThemes(void);
SCM scmUnbindKey(SCM keySpec);
SCM scmListBindings(void);
SCM scmBufferDirty(void);
SCM scmSetBufferDirty(SCM bool_scm);
SCM scmCloneTemplate(void);
SCM scmRegisterTemplate(SCM spec);
SCM scmQuit(void);
SCM scmOpenPrompt(void);
SCM scmFind(void);
SCM scmInsertTimestamp(void);
SCM scmDeleteCurrentLine(void);
SCM scmDeleteToEol(void);
SCM scmPageUp(void);
SCM scmPageDown(void);
SCM scmMoveHome(void);
SCM scmMoveEnd(void);
SCM scmOpenRepl(void);
SCM scmFocusRepl(void);
SCM scmSplitVertical(void);
SCM scmSplitHorizontal(void);
SCM scmNextWindow(void);
SCM scmPreviousWindow(void);
SCM scmCloseWindow(void);
SCM scmCloseBuffer(void);
SCM scmNextBuffer(void);
SCM scmPreviousBuffer(void);

SCM pluginsGetHook(const char *name);

/** @} */
