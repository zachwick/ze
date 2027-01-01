# ze

ze - zach's extensible text editor

ze is an extensible text editor that uses GNU Guile as its extension language. It supports running guile code as pre- and post- hooks upon opening a file, opening a directory, or saving a file. Syntax highlighting is provided by Guile plugins that load when a matching file is opened.

## Installation

First, you must install GNU Guile (and its related libraries) on your system. You can follow the [official installation instructions](https://www.gnu.org/software/guile/download/) or by simply doing

```
brew install guile
```

if you are using macOS.

Next, clone the repo:

```
git clone git@github.com:zachwick/ze
cd ze
make install
```

`make install` builds ze, copies the binary to `~/.local/bin`, and installs missing files under `~/.ze`. ze loads `~/.ze/zerc.scm` from `$HOME`. Required startup files are `~/.ze/zerc.scm`, `~/.ze/plugins/keymap.scm`, `~/.ze/plugins/status.scm`, `~/.ze/plugins/commands.scm`, `~/.ze/plugins/directory.scm`, `~/.ze/plugins/editing.scm`, `~/.ze/plugins/repl.scm`, and `~/.ze/plugins/themes/default.scm`. Startup stops with an error if any of those files, `ze_config`, or a required hook is missing.

`make install` copies a shipped file only when that destination path does not already exist, so local edits to `zerc.scm` or a plugin are kept.

### Upgrading from 1.0.0

1. Run `make install` from a 2.0 checkout. That adds the new required plugins and leaves an existing `~/.ze/zerc.scm` in place.
2. Keep the 1.0 hooks in `zerc.scm`. The old `notes_template` and `readme_template` variables are unused; templates now load from `~/.ze/plugins/templates/`.
3. If `~/.ze/plugins` still contains the 1.0 demo plugins `hello.scm`, `format.scm`, `go-to-line.scm`, `file-header.scm`, or `save-and-format.scm`, move them to `~/.ze/plugins/examples/` or delete them. Those files load at startup and can replace `C-g` or `postSaveHook`.
4. Restart ze. `C-o` now keeps the current file open, directories open in Directory Mode, and Tab indents.

To refresh a shipped plugin you have not customized, copy that file from the repo into `~/.ze/plugins`.

## CLI Usage

Use `ze` to start ze, or use `ze <filename>` to start ze and open `filename` all at once.

### Documentation

- [Modules](modules.html)
- [Files](files.html)
- [Classes](annotated.html)

## Default Keybindings

The shipped chords are bound by `~/.ze/plugins/keymap.scm` through `bind-key`. `~/.ze/zerc.scm` and later plugins can replace or remove any of them.

| chord | name | description |
| -- | -- | -- |
| CTRL-o | open path | Prompts the user for a path to open in ze. The current file stays open, and the selected window switches to the new file. If that path is already open, the window switches to the existing buffer. A directory opens as a read-only Directory Mode listing. |
| CTRL-w | write to file | Write/Save the current buffer to a file. If the buffer does not have a filepath associated with it, the user will be prompted for a save location. Directory Mode listings cannot be saved. |
| CTRL-q | quit | Quit ze. Warns if any open buffer has unsaved changes. |
| CTRL-t | clone a template | Prompts the user for a template to clone into the current buffer. |
| CTRL-s | forward search | Prompt the user for a string to search forward in the document for. While searching, CTRL-n moves to the next match and CTRL-b moves to the previous match. ESC quits searching and returns the cursor to the original position prior to beginning searching. ENTER quits searching and leaves the cursor at the current match. |
| CTRL-j | next error | Jump to the next `file:line` location from the last build or test. |
| Tab | indent | Inserts one indentation level. Makefile buffers insert a literal tab. |
| Enter | new line | Inserts a newline and keeps the current indentation. |
| CTRL-d | delete line | Deletes the entire line that the cursor is currently on. |
| CTRL-k | delete rest of line | Deletes the line from the cursor's current position to the end of the current line. |
| CTRL-h | delete character | Deletes the character at the cursor's position. |
| CTRL-x | open REPL | Opens or focuses the Guile Scheme REPL buffer |
| CTRL-\| | split vertical | Two panes side by side; open files with CTRL-o in the focused pane |
| CTRL-_ | split horizontal | Two panes stacked |
| CTRL-u | next window | Move focus to the next pane |
| CTRL-y | previous window | Move focus to the previous pane |
| CTRL-c | close buffer | Close the current saved buffer, keep the window open, and show the previous buffer. A buffer with unsaved changes stays open. Closing the last buffer leaves one empty unnamed buffer |
| CTRL-+ | close window | When split, close the focused pane and keep every open file loaded |
| CTRL-] | next buffer | Show the next open file in the selected window |

`insert-timestamp!` remains available from the `CTRL-x` REPL.

### Closing buffers

`CTRL-c` closes the buffer in the selected window and leaves that window open. The window then shows the previous buffer in the cyclic list: the buffer before the closed one, or the last buffer when the closed buffer was first. Any other pane that was showing the closed buffer also switches to that previous buffer.

A buffer with unsaved changes stays open, and the status line asks you to save it first. Closing the last remaining buffer leaves one empty unnamed buffer. `close-buffer!` follows the same rules and returns `#t` when the buffer closed.

`CTRL-+` closes the focused split pane. Every open buffer stays loaded. When the editor has one pane, that key leaves the layout unchanged.

### Directory Mode

Open a directory with `ze <directory>` or `CTRL-o`. The listing is a read-only Directory Mode buffer. Directory names use the active theme's `directory` color and file names use the `normal` color. Expanded directories show `v`; collapsed directories show `>`.

| chord | name | description |
| -- | -- | -- |
| Arrow keys | move | Move through the visible names |
| Enter | open or toggle | Open the selected file in a new buffer, expand or collapse a subdirectory, reload `.`, or replace the listing with the parent when the entry is `..` |
| / | filter | Prompt for a filter string. Matching branches stay visible and expanded. An empty filter restores the full listing |
| CTRL-c | close buffer | Close the listing and keep the window open |

`CTRL-w` reports that a Directory Mode listing cannot be saved. Editing keys report that the listing is read-only. Directory Mode needs `~/.ze/plugins/directory.scm`.

### Guile REPL

Press `CTRL-x` to open or focus the Guile REPL buffer. With one pane, ze splits horizontally and places the REPL in the lower pane. The buffer is a Scheme transcript: type after the last `scheme@(guile-user)>` prompt, edit with the normal cursor keys, and press Enter to evaluate a complete form. Incomplete input inserts a continuation line. `CTRL-w` reports that the REPL cannot be saved.

| chord | name | description |
| -- | -- | -- |
| Enter | evaluate | Evaluate the current input, or continue an incomplete form |
| CTRL-p | previous history | Recall the previous REPL input when the cursor is in the input region; otherwise move up |
| CTRL-n | next history | Recall the next REPL input when the cursor is in the input region; otherwise move down |
| CTRL-u / CTRL-y | switch pane | Move between the file pane and the REPL pane |
| CTRL-x | focus REPL | Reopen or focus the existing REPL buffer |

`(help)` prints usage, example forms such as `(toggle-comment)`, `(set-theme! "zenburn")`, `(build)`, and `(git-status)`, and a short key list into the transcript. Submitted forms run against the file that was focused when the REPL was opened or shown. ze identifies the REPL by its buffer flag, so a real file named `*Guile REPL*.scm` stays a normal buffer. The REPL needs `~/.ze/plugins/repl.scm`.

### Moving the cursor

| chord | name | description |
| -- | -- | -- |
| CTRL-p | move cursor up | Moves the cursor up one line and either in the same column or the right-most column if the previous line does not contain a character in the original column. |
| CTRL-n | move cursor down | Moves the cursor down one line and either in the same column or the right-most column if the previous line does not contain a character in the original column. |
| CTRL-f | move cursor forward | Moves the cursor one column to the right. |
| CTRL-b | move cursor backward | Moves the cursor one column to the left. |
| CTRL-v | move page down | Moves the cursor to the beginning of the next page of content. |
| CTRL-g | move page up | Moves the cursor to the beginning of the previous page of content. |

## Advanced Usage

### Plugin System

ze supports Guile Scheme plugins that are automatically loaded at startup.

- **Location**: Place `.scm` files in `~/.ze/plugins`. All non-hidden `.scm` files in that directory are loaded when ze starts.
- **Default keymap**: `~/.ze/plugins/keymap.scm` binds the shipped chords with `bind-key`. It loads before `~/.ze/zerc.scm` and the other plugins, so either of those can replace a default.
- **Default status text**: `~/.ze/plugins/status.scm` sets the status formatter, welcome line, and startup help. It loads before `~/.ze/zerc.scm`, so user config can replace any of those strings.
- **Shared helpers**: `~/.ze/plugins/commands.scm` loads before `~/.ze/zerc.scm` and defines helpers used by the build, formatter, and Git plugins.
- **Developer plugins**: `editing.scm`, `build.scm`, `formatter.scm`, `git.scm`, and `repl.scm` define editing, project, Git, and REPL procedures.
- **Theme plugins**: Color themes live in `~/.ze/plugins/themes/*.scm`. `default.scm` loads first so it is the initial theme. Later theme files, `zerc.scm`, and the REPL can register more themes or call `set-theme!`.
- **Syntax plugins**: Language highlighting lives in `~/.ze/plugins/syntax/*.scm`. At startup ze only reads each file's `(syntax-plugin-matches ...)` form. Keyword lists and the rest of the plugin load the first time a matching file is opened.
- **Template plugins**: Templates live in `~/.ze/plugins/templates/*.scm`. Each file calls `register-template!`.
- **Examples**: `make install` creates `~/.ze/plugins` and copies missing shipped plugins from this repo, including `plugins/syntax/`, `plugins/templates/`, `plugins/themes/`, `keymap.scm`, `status.scm`, `commands.scm`, `directory.scm`, `editing.scm`, `repl.scm`, `build.scm`, `formatter.scm`, and `git.scm`. Demo plugins live in `plugins/examples/` and install to `~/.ze/plugins/examples/`, which ze does not load.
- **Key bindings**: Use `(bind-key key-spec procedure)` to bind keys from Scheme.
  - Key specs can be a single character (e.g., `"y"`) or a Control chord like `"C-y"`, `"C-]"`, `"C-|"`, `"C-_"`, or `"C-+"`.
  - Directory Mode bindings run first, then REPL bindings. Otherwise a `bind-key` procedure runs when one is bound. An unbound printable character is inserted.
  - `(bind-directory-key! key-spec procedure)` binds a key that runs only while the focused buffer is a directory listing. Directory bindings are checked before global plugin bindings.
  - `(bind-repl-key! key-spec procedure)` binds a key that runs only while the focused buffer is the Guile REPL.
- **Guile REPL**: Press `CTRL-x` to open or focus the `*Guile REPL*.scm` buffer. With one pane, ze splits horizontally and shows the REPL below the current file. Submitted forms run against the file that was focused when the REPL was opened or shown. Type `(help)` for usage and examples.

Minimal plugin example (`~/.ze/plugins/hello.scm`):

```scheme
(display "ze: loaded plugin hello.scm") (newline)

(define (ze-hello)
  (set-editor-status "Hello from ze plugin!"))

(bind-key "C-z" ze-hello)
```

#### Example Plugins

- **hello.scm** (`C-z`): Sets a friendly status message to demonstrate key binding (uses `C-z` so the default `C-y` previous-window chord remains available). Copy it from `~/.ze/plugins/examples/` into `~/.ze/plugins` to load it.
- **format.scm** (`C-l`): Trims trailing whitespace from all lines in the buffer and reports how many lines changed.
- **go-to-line.scm** (`C-g`): Prompts for a line number and moves the cursor there, refreshing the screen.
- **file-header.scm**: Inserts a simple 3-line header at the top with file name and detected type; bind `insert-file-header` from `zerc.scm`.
- **save-and-format.scm** (hook): Implements `postSaveHook` to trim trailing whitespace after saving; if changes were made it re-saves and refreshes the screen, returning a summary string.
- **directory.scm**: Makes directory listings interactive Directory Mode buffers. Directory names use the active theme's `directory` color and file names use the `normal` color. Enter opens a file, expands or collapses a subdirectory, and `/` filters the visible names.
- **repl.scm**: Implements the Guile REPL buffer: prompt, transcript, Enter evaluation, incomplete-form continuation, `C-p` / `C-n` history, and `(help)`.
- **keymap.scm**: Binds the shipped default chords.
- **status.scm**: Sets the status formatter, welcome line, and startup help.
- **templates/**: Registers the Notes and README templates.

You can remove or modify these by editing/deleting the corresponding files under `~/.ze/plugins`. Demo plugins stay unloaded until you copy them out of `examples/`.

Language highlighting plugins live under `plugins/syntax/`:

- **c.scm**, **python.scm**, **ruby.scm**, **php.scm**, **rust.scm**, **apl.scm**, **swift.scm**, **typescript.scm**, **scheme.scm**, **javascript.scm**, **go.scm**, **java.scm**, **shell.scm**, **json.scm**, **yaml.scm**, **toml.scm**, **makefile.scm**, and **markdown.scm**

Each file starts with `(syntax-plugin-matches ...)` and then calls `register-syntax!`. `keywords` are primary keywords and `types` are secondary keywords. A match pattern that starts with `.` is an extension compare; otherwise it is a substring of the filename. Re-registering the same `name` replaces that language.

#### Adding support for a new language

No C changes are required. Add one Scheme file under `~/.ze/plugins/syntax/` and restart ze.

1. Create `~/.ze/plugins/syntax/<language>.scm`. Use a non-hidden `.scm` filename. ze discovers files in that directory in sorted order.
2. Make the first form `(syntax-plugin-matches MATCH-LIST)`. Startup reads only this form, so keep the match patterns identical to the `match` field below.
3. Call `register-syntax!` with the language definition.
4. Restart ze, then open a file whose name matches the new patterns. The status bar filetype should show the new `name`.

Example: add Go highlighting in `~/.ze/plugins/syntax/go.scm`:

```scheme
(syntax-plugin-matches '(".go"))

(register-syntax!
 '((name . "go")
   (match . (".go"))
   (keywords . ("break" "case" "chan" "const" "continue" "default" "defer"
                "else" "fallthrough" "for" "func" "go" "goto" "if" "import"
                "interface" "map" "package" "range" "return" "select" "struct"
                "switch" "type" "var"))
   (types . ("bool" "byte" "complex64" "complex128" "error" "float32" "float64"
             "int" "int8" "int16" "int32" "int64" "rune" "string" "uint"
             "uint8" "uint16" "uint32" "uint64" "uintptr" "true" "false"
             "iota" "nil"))
   (line-comment . "//")
   (block-comment-start . "/*")
   (block-comment-end . "*/")
   (highlight-numbers . #t)
   (highlight-strings . #t)))
```

`register-syntax!` fields:

| Field | Meaning |
| -- | -- |
| `name` | Filetype shown in the status bar |
| `match` | Filename patterns used after the plugin loads |
| `keywords` | Primary keywords, drawn with the active theme's `keyword` color |
| `types` | Secondary keywords, drawn with the active theme's `type` color |
| `line-comment` | Start marker for a comment that runs to end of line |
| `block-comment-start` | Start marker for a multi-line comment |
| `block-comment-end` | End marker for a multi-line comment |
| `highlight-numbers` | `#t` to color numbers |
| `highlight-strings` | `#t` to color quoted strings |

Match rules:

- A pattern that starts with `.` matches that filename extension, so `".go"` matches `main.go`.
- Any other pattern matches as a substring of the filename, so `"Makefile"` matches a file named `Makefile`.
- The first discovered plugin whose patterns match the filename is loaded.

Keyword matching is whole-token: a keyword is highlighted when it is bounded by whitespace, the end of the line, or punctuation such as `, . ( ) + - / * = ~ % < > [ ] ;`.

To ship a language with ze, add the same file under `plugins/syntax/` in the repo and run `make install`. To replace an existing language, register the same `name` again from a later plugin or from the `Ctrl+x` REPL.

### Color themes

Highlight colors come from Scheme theme plugins. A theme plugin calls `register-theme!` with a name and a mapping from highlight classes to colors, the same way a syntax plugin registers keywords.

```scheme
(register-theme!
 '((name . "default")
   (colors . ((comment . cyan)
              (multiline-comment . cyan)
              (keyword . yellow)
              (type . green)
              (string . magenta)
              (number . red)
              (match . blue)
              (directory . blue)))))
```

`register-theme!` fields:

| Field | Meaning |
| -- | -- |
| `name` | Theme name used by `set-theme!` |
| `colors` | Alist of highlight class to color |
| `background` | Optional terminal background color |

Classes: `normal`, `comment`, `multiline-comment`, `keyword`, `type`, `string`, `number`, `match`, and `directory`.

Colors: `black` through `white`, their `bright-` variants, `default`, or an integer palette index from 0 to 255. Palette indexes 0–7 use the standard ANSI colors, 8–15 use the bright colors, and 16–255 use 256-color mode.

Omitted classes use the default foreground. If `multiline-comment` is omitted, it inherits `comment`. An omitted `background` leaves the terminal's default background. An unknown class or invalid color rejects the whole spec and returns `#f`. Re-registering the same `name` replaces that theme. The first registered theme becomes active.

The shipped themes are `~/.ze/plugins/themes/default.scm`, `~/.ze/plugins/themes/bright.scm`, and `~/.ze/plugins/themes/zenburn.scm`. Switch themes from `~/.ze/zerc.scm` or the `Ctrl+x` REPL:

```scheme
(set-theme! "zenburn")
```

`list-themes` returns the registered names.

### Status line and help text

C still draws the inverted status bar, the centered welcome line, and the message bar. A Scheme plugin owns the wording.

`status.scm` installs the default formatter, welcome line, and help string. Override any of them from `zerc.scm` or a later plugin.

```scheme
(set-status-formatter!
 (lambda ()
   (let ((name (or (get-filename) "[No Name]"))
         (lines (buffer-line-count))
         (line (+ 1 (cadr (get-cursor)))))
     (cons (string-append (substring name 0 (min 20 (string-length name)))
                          " - " (number->string lines) " lines "
                          (if (buffer-dirty?) "(modified)" ""))
           (string-append (or (get-filetype) "no ft") " | "
                          (number->string line) "/" (number->string lines))))))

(set-welcome-message! (string-append "ze -- version " (ze-version)))
(set-help-message! "HELP: C-o open | C-w save | C-q quit")
```

The status formatter is a zero-argument procedure. It may return a pair `(left . right)` or a single string for the left side. It can read buffer state with `get-filename`, `buffer-line-count`, `buffer-dirty?`, `get-filetype`, and `get-cursor`. A missing, failing, or malformed formatter leaves the bar empty.

`set-welcome-message!` and `set-help-message!` accept a string or a zero-argument procedure. A procedure is evaluated once when it is set. Pass `#f` to clear the formatter, welcome line, or help text. `ze-version` returns the version used by the default welcome line.

Startup shows the help message after plugins load, unless a plugin has already set a status message.

`status.scm` also defines `add-status-segment!`. A later plugin can append text to the default status bar, which is how `git.scm` shows the current branch. A custom formatter installed from `zerc.scm` replaces the default formatter, including those segments.

### Developer plugins

Press `Ctrl+x` and evaluate a procedure in the Guile REPL.

`editing.scm` rebinds Enter and Tab, and defines `toggle-comment`, `duplicate-line`, `move-line-up`, `move-line-down`, `join-lines`, `indent-line`, and `dedent-line`. `insert-timestamp!` is available from the REPL.

`build.scm` finds a project root from `Makefile`, `Cargo.toml`, `go.mod`, `package.json`, or `pyproject.toml`. `(build)` and `(test)` save a named dirty buffer, run the matching command, and show the output in the other pane. `(run-command)` prompts for a shell command. `(next-error)`, `(previous-error)`, and `(jump-to-error)` open `file:line` locations from that output. These procedures wait until the external program finishes. `Ctrl+j` also calls `next-error`.

`formatter.scm` defines `format-buffer`. The default formatters are `clang-format`, `rustfmt`, `black`, `prettier`, `gofmt`, and `shfmt`. A failed formatter leaves the buffer unchanged. Add or replace a formatter with `(register-formatter! filetype command)`, where `command` is an argument list and `%f` is replaced with the filename.

`git.scm` shows the branch in the status bar and defines `git-diff`, `git-status`, `git-blame`, and `git-refresh`.

#### Guile Hooks

| guile function |  returns | description |
| -- | -- | -- |
| preSaveHook | string | called prior to writing buffer to file. |
| postSaveHook | string | called after writing buffer to file. |
| preDirOpenHook | string | called prior to opening a directory in ze. |
| postDirOpenHook | string | called after opening a directory in ze. |
| preFileOpenHook | string | called prior to opening a file into a buffer. |
| postFileOpenHook | string | called after opening a file into a buffer. |

#### Scheme API (bindings)

The following Scheme procedures are available to plugins. Return values are noted where relevant.

- **Status and key bindings**
  - `set-editor-status(string)` — set the status line message.
  - `bind-key(key-spec, procedure)` — bind a key to a Scheme procedure (e.g., `"C-y"`, `"g"`).
  - `bind-directory-key!(key-spec, procedure)` — bind a key that runs only while a directory listing is focused.
  - `bind-repl-key!(key-spec, procedure)` — bind a key that runs only while the Guile REPL is focused.
  - `unbind-key(key-spec)` — remove a key binding.
  - `list-bindings()` — returns a list of `(key . procedure)` pairs.
  - `set-status-formatter!(procedure)` — set the procedure that returns status-bar text.
  - `set-welcome-message!(text)` — set the empty-buffer welcome line.
  - `set-help-message!(text)` — set the startup help message.
  - `ze-version()` — return the editor version string.
  - `quit!()` — quit, confirming first when a buffer has unsaved changes.
  - `open-prompt!()` — prompt for a path and open it.
  - `find!()` — start interactive forward search.
  - `open-repl!()` — open or focus the Guile REPL buffer.
  - `buffer-repl?()` — `#t` when the focused buffer is the Guile REPL.
  - `repl-visible?()` — `#t` when any pane is showing the Guile REPL.
  - `focus-repl!()` — focus a visible REPL pane without creating a split.
  - `focused-buffer-index()` — return the focused pane's buffer index.
  - `show-buffer!(index)` — show a loaded buffer in the focused pane.
  - `repl-source-index()` — return the buffer index that REPL forms evaluate against, or `-1`.
  - `repl-buffer-index()` — return the loaded Guile REPL buffer index, or `#f`.
  - `repl-eval(source)` — evaluate Scheme source and return captured output plus the written value or error text.
  - `repl-input-start()` — return `(col row)` for the start of the editable REPL input.
  - `set-repl-input-start!(col, row)` — set the start of the editable REPL input.
  - `insert-timestamp!()` — insert the current timestamp at the cursor.
  - `delete-current-line!()` — delete the line under the cursor.
  - `delete-to-eol!()` — delete from the cursor to the end of the current line.
  - `page-up!()` / `page-down!()` — move the cursor by one screen.
  - `move-home!()` / `move-end!()` — move to the start or end of the current line.

- **Buffer content**
  - `buffer->string()` → string of the entire buffer.
  - `buffer-line-count()` → number of lines.
  - `get-line(index)` → string at `index` (0-based) or `#f` if out of range.
  - `set-line!(index, string)` — replace contents of line at `index`.
  - `insert-line!(index, string)` — insert a new line at `index`.
  - `append-line!(string)` — append a new line to the end of the buffer.
  - `delete-line!(index)` — delete the line at `index`.
  - `set-line-kind!(index, kind)` — mark a directory-listing row as `"directory"` or `"file"`. Directory rows use the active theme's `directory` color.
  - `insert-text!(string)` — insert text at the cursor (handles `\n`).
  - `insert-char!(char|string)` — insert a single character at the cursor.
  - `insert-newline!()` — insert a newline at the cursor.
  - `delete-char!()` — delete the character at the cursor.

- **Cursor and viewport**
  - `get-cursor()` → pair `(x y)` of cursor column and line (0-based).
  - `set-cursor!(x, y)` — move cursor to column `x`, line `y` (clamped to buffer bounds).
  - `move-cursor!(direction)` — move one step; `direction` is one of `"left"|"right"|"up"|"down"`.
  - `screen-size()` → pair `(rows cols)` of the current screen.
  - `refresh-screen!()` — force a screen refresh.

- **File I/O and filenames**
  - `open-file!(path)` — open a file, keeping already open files loaded. If the path is already open, switch the selected window to that buffer.
  - `open-directory-here!(path)` — replace the focused buffer with a Directory Mode listing for `path`.
  - `path-directory?(path)` → `#t` if `path` names a directory.
  - `buffer-directory?()` → `#t` if the focused buffer is a Directory Mode listing.
  - `next-buffer!()` / `previous-buffer!()` — cycle the file shown in the selected window.
  - `close-buffer!()` — close the focused buffer if it is saved, keep the window open, and show the previous buffer. Returns `#t` when the buffer closed, or `#f` when unsaved changes keep it open. Closing the last buffer leaves one empty unnamed buffer.
  - `save-file!()` — save current buffer to disk. Directory Mode listings cannot be saved.
  - `get-filename()` → current filename string or `#f` if unsaved.
  - `set-filename!(path)` — set (or change) the current buffer filename and select syntax.
  - `prompt(message)` → read a line of input from the user or `#f` if cancelled.

- **Search**
  - `search-forward!(query)` → pair `(y x)` of the next match location or `#f` if none.

- **Syntax highlighting**
  - `select-syntax-for-filename!(path)` — set syntax by pretending the buffer is named `path`.
  - `get-filetype()` → current filetype string or `#f`.
  - `get-comment-markers()` — return the active language's line, block-start, and block-end markers.
  - `register-syntax!(spec)` — register or replace a language from an alist with `name`, `match`, `keywords`, `types`, comment markers, and highlight flags.
  - `syntax-plugin-matches(patterns)` — declare filename patterns so a syntax plugin can be discovered without loading its keyword lists.
  - `list-syntax()` → list of registered filetype names.

- **Themes**
  - `register-theme!(spec)` — register or replace a color theme from an alist.
  - `set-theme!(name)` — activate a registered theme.
  - `list-themes()` — return registered theme names.

- **Dirty state**
  - `buffer-dirty?()` → `#t` if the buffer has unsaved changes.
  - `set-buffer-dirty!(boolean)` — mark buffer as dirty/clean.

- **Windows**
  - `split-vertical!()` / `split-horizontal!()` — create a two-pane layout showing the current file.
  - `next-window!()` / `previous-window!()` — cycle the active pane.
  - `close-window!()` — close the focused pane when split and keep open files loaded. Returns `#t` if a pane closed.
  - `window-count()` — return the number of open panes.

- **Templates**
  - `clone-template!()` — invoke the template cloning prompt.
  - `register-template!(spec)` — register or replace a template from an alist with `name`, `key`, and either `path` or `generator`.

### Templates

`CTRL-t` prompts for a registered template and inserts it at the end of the current buffer. Notes and README are registered by `~/.ze/plugins/templates/notes.scm` and `~/.ze/plugins/templates/readme.scm`.

Add a template by creating a new `.scm` file in `~/.ze/plugins/templates/`:

```scheme
(register-template!
 `((name . "Email")
   (key . "e")
   (path . ,(string-append (getenv "HOME") "/.ze/templates/email"))))
```

A `generator` procedure can return the template text instead of naming a `path`. Re-registering the same `name` replaces that template.

## License

ze is copyright 2018, 2019, 2020, 2024, 2025, 2026 zach wick <zach@zachwick.com> and is licensed
under the GNU GPLv3 or later. You can find a copy of the GNU GPLv3
included in the project as the file named [LICENSE.txt](LICENSE.txt).
