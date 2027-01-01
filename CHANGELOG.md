# Changelog

## Unreleased

### Editor

- `C-x` opens a Guile REPL buffer in a horizontal split instead of a one-line Scheme prompt.
- The REPL keeps a transcript, evaluates complete forms, continues incomplete input, and cycles history with `C-p` / `C-n`.
- `(help)` prints REPL usage and example commands into the transcript.
- Evaluation captures `display` output. Build and Git command output appends to the REPL when that buffer is visible.
- Submitted REPL forms run against the file that was focused when the REPL was opened or shown, then the REPL pane is restored before the result is written.
- The REPL is identified by its buffer flag, so a real file named `*Guile REPL*.scm` can be opened separately.
- The REPL buffer stays clean and cannot be saved. `~/.ze/plugins/repl.scm` is a required startup file.

## 2.0.0

ze 2.0.0 is the first release after 1.0.0 (`6e08d91`). Default editor behavior now lives in Guile plugins under `~/.ze`, and several 1.0 contracts no longer hold.

### Breaking changes

- Default keybindings load from `~/.ze/plugins/keymap.scm`. Without that file, shipped chords such as arrows, `C-q`, and `C-w` are unbound.
- Syntax highlighting loads from lazy `~/.ze/plugins/syntax/` plugins instead of tables compiled into C.
- Templates register from `~/.ze/plugins/templates/` with `register-template!`. The 1.0 `notes_template` and `readme_template` variables in `zerc.scm` are unused.
- The status bar, welcome line, and startup help come from `~/.ze/plugins/status.scm`.
- `C-o` keeps the current file open. Directories open as read-only Directory Mode listings.
- Tab / `C-i` indents. `insert-timestamp!` is available from the `C-x` REPL.
- ze loads `~/.ze/zerc.scm` from `$HOME`. Startup stops with an error if that file, a required hook, `ze_config`, or a required shipped plugin is missing.

### Editor

- Up to 16 open buffers and a two-pane horizontal or vertical split.
- Directory Mode can expand subdirectories and filter names.
- Color themes register from `~/.ze/plugins/themes/`.
- Auto-indent, comment toggle, and line commands ship in `editing.scm`.
- Build, format, and Git helpers ship as Scheme plugins invoked from the Guile REPL.

### Install and upgrade

- `make install` copies missing files under `~/.ze` and leaves existing files unchanged.
- Demo plugins install to `~/.ze/plugins/examples/` and are not loaded until copied into `~/.ze/plugins`.
- After upgrading from 1.0.0, run `make install`, keep the existing hooks in `zerc.scm`, and move leftover demo plugins out of `~/.ze/plugins` if you do not want them to replace default chords or `postSaveHook`.

## 1.0.0

Initial release of ze.
