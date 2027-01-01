# ze

**ze** - zach's extensible text editor

ze is an extensible text editor that uses GNU Guile as its extension language. It supports running guile code as pre- and post- hooks upon opening a file, opening a directory, or saving a file. Syntax highlighting is provided by Guile plugins that load when a matching file is opened.

See [the docs](https://zachwick.github.io/ze/) for more information.

## Features

- **Simple and lightweight**: Minimal text editor with essential functionality
- **Extensible**: Uses GNU Guile for scripting and customization
- **Syntax highlighting**: C, Python, Ruby, PHP, Rust, APL, Swift, TypeScript, Scheme, JavaScript, Go, Java, shell, JSON, YAML, TOML, Makefile, and Markdown via lazy-loaded Guile plugins
- **Editing helpers**: Auto-indent, comment toggle, and line commands
- **Build, format, and Git**: Run project commands, format the buffer, and inspect Git status from the Guile REPL
- **Color themes**: Highlight colors come from Scheme theme plugins; switch or replace them without changing C
- **Status and help text**: The status bar, welcome line, and startup help are supplied by a Scheme plugin
- **Hooks system**: Pre- and post- hooks for file operations
- **Template system**: Clone templates registered by Scheme plugins
- **Search functionality**: Forward search with navigation
- **Split windows**: Two panes (horizontal or vertical), open a file per pane, cycle focus with keyboard shortcuts
- **Open buffers**: Keep several files loaded, cycle them in the selected window, and close a saved buffer without closing the window
- **Directory Mode**: Browse a read-only listing, expand subdirectories in place, and filter names
- **Cross-platform**: Works on macOS, Linux, and other Unix-like systems

## Installation

### Prerequisites

First, you must install GNU Guile (and its related libraries) on your system. You can follow the [official installation instructions](https://www.gnu.org/software/guile/download/) or by simply doing:

```bash
brew install guile
```

if you are using macOS.

### Building from Source

1. **Clone the repository**:
  ```bash
   git clone git@github.com:zachwick/ze
   cd ze
  ```
2. **Build and install**:
  ```bash
   make install
  ```

`make install` builds `ze`, copies the binary to `~/.local/bin`, and installs missing files under `~/.ze`. ze loads `~/.ze/zerc.scm` from `$HOME`. Required startup files are `~/.ze/zerc.scm`, `~/.ze/plugins/keymap.scm`, `~/.ze/plugins/status.scm`, `~/.ze/plugins/commands.scm`, `~/.ze/plugins/directory.scm`, `~/.ze/plugins/editing.scm`, `~/.ze/plugins/repl.scm`, and `~/.ze/plugins/themes/default.scm`. Startup stops with an error if any of those files, `ze_config`, or a required hook is missing.

`make install` copies a shipped file only when that destination path does not already exist, so local edits to `zerc.scm` or a plugin are kept.

### Upgrading from 1.0.0

1. Run `make install` from a 2.0 checkout. That adds the new required plugins and leaves an existing `~/.ze/zerc.scm` in place.
2. Keep the 1.0 hooks in `zerc.scm`. The old `notes_template` and `readme_template` variables are unused; templates now load from `~/.ze/plugins/templates/`.
3. If `~/.ze/plugins` still contains the 1.0 demo plugins `hello.scm`, `format.scm`, `go-to-line.scm`, `file-header.scm`, or `save-and-format.scm`, move them to `~/.ze/plugins/examples/` or delete them. Those files load at startup and can replace `C-g` or `postSaveHook`.
4. Restart ze. `C-o` now keeps the current file open, directories open in Directory Mode, and Tab indents.

To refresh a shipped plugin you have not customized, copy that file from the repo into `~/.ze/plugins`.

## Usage

### Basic Usage

- Start ze: `ze`
- Open a file: `ze <filename>`

### Default Keybindings

The shipped chords are bound by `~/.ze/plugins/keymap.scm`. Override them from `~/.ze/zerc.scm` or a plugin with `bind-key` and `unbind-key`.

#### Guile Scheme REPL


| Key      | Action      | Description               |
| -------- | ----------- | ------------------------- |
| `Ctrl+x` | Open a REPL | Opens or focuses the Guile Scheme REPL buffer |
| `Enter` | Evaluate | Evaluate the current REPL input, or continue an incomplete form |
| `Ctrl+p` / `Ctrl+n` | History | Cycle REPL history while the cursor is in the input region |
| `(help)` | REPL help | Print usage and example commands into the transcript |


#### File Operations


| Key      | Action         | Description                                                      |
| -------- | -------------- | ---------------------------------------------------------------- |
| `Ctrl+j` | Next error | Jump to the next `file:line` location from the last build or test |
| `Ctrl+o` | Open path      | Open another file or directory and keep the current buffer loaded |
| `Ctrl+w` | Write to file  | Write/Save the current buffer to a file. Directory Mode listings stay read-only |
| `Ctrl+c` | Close buffer   | Close the current saved buffer, keep the window open, and show the previous buffer |
| `Ctrl+q` | Quit           | Quit ze. Warns if any open buffer has unsaved changes            |
| `Ctrl+t` | Clone template | Prompts the user for a template to clone into the current buffer |


#### Search


| Key      | Action         | Description                                           |
| -------- | -------------- | ----------------------------------------------------- |
| `Ctrl+s` | Forward search | Prompt for a string to search forward in the document |
| `Ctrl+n` | Next match     | Move to the next search match (while searching)       |
| `Ctrl+b` | Previous match | Move to the previous search match (while searching)   |
| `ESC`    | Quit search    | Quit searching and return cursor to original position |
| `Enter`  | Accept match   | Quit searching and leave cursor at current match      |


#### Editing


| Key      | Action              | Description                                             |
| -------- | ------------------- | ------------------------------------------------------- |
| `Tab` | Indent | Inserts one indentation level. Makefile buffers insert a literal tab |
| `Enter` | New line | Inserts a newline and keeps the current indentation |
| `Ctrl+d` | Delete line         | Deletes the entire line that the cursor is currently on |
| `Ctrl+k` | Delete rest of line | Deletes from cursor position to end of line             |
| `Ctrl+h` | Delete character    | Deletes the character at cursor position                |


#### Navigation


| Key      | Action        | Description                               |
| -------- | ------------- | ----------------------------------------- |
| `Ctrl+p` | Move up       | Move cursor up one line                   |
| `Ctrl+n` | Move down     | Move cursor down one line                 |
| `Ctrl+f` | Move forward  | Move cursor one column to the right       |
| `Ctrl+b` | Move backward | Move cursor one column to the left        |
| `Ctrl+v` | Page down     | Move cursor to beginning of next page     |
| `Ctrl+g` | Page up       | Move cursor to beginning of previous page |


#### Windows (split panes)


| Key      | Action           | Description                                      |
| -------- | ---------------- | ------------------------------------------------ |
| `Ctrl+\|`| Split vertical   | Split the editor into left and right panes       |
| `Ctrl+_` | Split horizontal | Split the editor into top and bottom panes       |
| `Ctrl+u` | Next window      | Move keyboard focus to the next pane (wraps)     |
| `Ctrl+y` | Previous window  | Move keyboard focus to the previous pane (wraps) |
| `Ctrl+-+` | Close window     | When split, close the focused pane and keep every open file loaded |
| `Ctrl+]` | Next buffer      | Show the next open file in the selected window (wraps) |


Use `Ctrl+o` to open another file without closing the current one. If that path is already open, the selected window switches to it. A split shows the same file in the new pane; cycle each pane separately. `previous-buffer!` moves the selected window to the previous open file.

The same actions are available from Scheme: `split-vertical!`, `split-horizontal!`, `next-window!`, `previous-window!`, `close-window!`, `close-buffer!`, `next-buffer!`, `previous-buffer!` (see Advanced Usage).

#### Directory Mode

Open a directory with `ze <directory>` or `Ctrl+o`. The listing is a read-only Directory Mode buffer. Directory names use the active theme's `directory` color and file names use the `normal` color. Expanded directories show `v`; collapsed directories show `>`.

| Key | Action | Description |
| --- | --- | --- |
| Arrow keys | Move | Move through the visible names |
| `Enter` | Open or toggle | Open a file in a new buffer, expand or collapse a subdirectory, reload `.`, or replace the listing with the parent for `..` |
| `/` | Filter | Prompt for a filter. Matching branches stay visible and expanded. An empty filter restores the full listing |
| `Ctrl+c` | Close buffer | Close the listing and keep the window open |

`Ctrl+w` reports that a Directory Mode listing cannot be saved. Editing keys report that the listing is read-only. Directory Mode needs `~/.ze/plugins/directory.scm`; `make install` copies that plugin.

## Advanced Usage

### Plugin System

ze supports Guile Scheme plugins that are automatically loaded at startup.

- **Location**: Plugins are `.scm` files placed in `~/.ze/plugins`. All non-hidden `.scm` files in that directory are loaded at startup.
- **Default keymap**: `~/.ze/plugins/keymap.scm` binds the shipped chords with `bind-key`. It loads before `~/.ze/zerc.scm` and the other plugins, so either of those can replace or remove a default with `bind-key` or `unbind-key`.
- **Default status text**: `~/.ze/plugins/status.scm` sets the status formatter, welcome line, and startup help. It loads before `~/.ze/zerc.scm`, so user config can replace any of those strings.
- **Shared helpers**: `~/.ze/plugins/commands.scm` loads before `~/.ze/zerc.scm` and defines helpers used by the build, formatter, and Git plugins.
- **Developer plugins**: `editing.scm`, `build.scm`, `formatter.scm`, `git.scm`, and `repl.scm` define editing, project, Git, and REPL procedures.
- **Theme plugins**: Color themes live in `~/.ze/plugins/themes/*.scm`. `default.scm` loads first so it is the initial theme. Later theme files, `zerc.scm`, and the REPL can register more themes or call `set-theme!`.
- **Syntax plugins**: Language highlighting lives in `~/.ze/plugins/syntax/*.scm`. At startup ze only reads each file's `(syntax-plugin-matches ...)` form. The rest of the plugin, including keyword lists, loads the first time a matching file is opened.
- **Template plugins**: Templates live in `~/.ze/plugins/templates/*.scm`. Each file calls `register-template!` with a name, a selector key, and either a file path or a Scheme generator.
- **Examples**: `make install` creates `~/.ze/plugins` and copies missing shipped plugins from the repo, including `plugins/syntax/`, `plugins/templates/`, `plugins/themes/`, `keymap.scm`, `status.scm`, `commands.scm`, `directory.scm`, `editing.scm`, `repl.scm`, `build.scm`, `formatter.scm`, and `git.scm`. Demo plugins live in `plugins/examples/` and install to `~/.ze/plugins/examples/`, which ze does not load. Copy an example into `~/.ze/plugins` to enable it. Existing installs need the required files copied in before highlighting, Directory Mode, the default keymap, templates, themes, status text, and developer commands work.
- **API exposed to Scheme** (non-exhaustive):
  - `set-editor-status(string)` — set the status line message
  - `bind-key(key-spec, procedure)` — bind a key to a Scheme procedure
  - `bind-directory-key!(key-spec, procedure)` — bind a key that runs only in a directory listing
  - `unbind-key(key-spec)` — remove a key binding
  - `register-syntax!(spec)` — register or replace a language definition from an alist
  - `syntax-plugin-matches(patterns)` — declare filename patterns for a syntax plugin
  - `list-syntax()` — return registered filetype names
  - `register-theme!(spec)` — register or replace a color theme from an alist
  - `set-theme!(name)` — activate a registered theme
  - `list-themes()` — return registered theme names
  - `set-status-formatter!(procedure)` — set the procedure that returns status-bar text
  - `set-welcome-message!(text)` — set the empty-buffer welcome line
  - `set-help-message!(text)` — set the startup help message
  - `ze-version()` — return the editor version string
  - `register-template!(spec)` — register or replace a template from an alist
  - `quit!`, `open-prompt!`, `find!`, `open-repl!` — quit, open a path, search, and open the Guile REPL buffer
  - `buffer-repl?`, `repl-visible?`, `focus-repl!` — inspect or focus the REPL buffer
  - `focused-buffer-index`, `show-buffer!`, `repl-source-index`, `repl-buffer-index` — inspect panes and retarget the focused pane during REPL evaluation
  - `bind-repl-key!(key-spec, procedure)` — bind a key that runs only while the REPL is focused
  - `repl-eval(source)` — evaluate Scheme source and return captured output plus the written value
  - `repl-input-start`, `set-repl-input-start!(col, row)` — read or set the editable REPL input origin
  - `insert-timestamp!`, `delete-current-line!`, `delete-to-eol!` — timestamp and line editing commands
  - `page-up!`, `page-down!`, `move-home!`, `move-end!` — viewport and line-edge commands
  - `buffer-directory?()` — `#t` when the focused buffer is a directory listing
  - `path-directory?(path)` — `#t` when `path` names a directory
  - `open-directory-here!(path)` — replace the focused listing with another directory
  - `set-line-kind!(index, kind)` — mark a directory-listing row as `"directory"` or `"file"`
  - `split-vertical!`, `split-horizontal!` — create a two-pane layout showing the current file
  - `next-window!`, `previous-window!` — cycle the active pane
  - `close-window!` — close the focused pane when split and keep open files loaded (`#t` if it closed)
  - `close-buffer!` — close the focused buffer if it is saved, keep the window open, and show the previous buffer (`#t` if it closed). Closing the last buffer leaves one empty unnamed buffer
  - `next-buffer!`, `previous-buffer!` — cycle the file shown in the selected window
  - `get-comment-markers()` — return the active language's line, block-start, and block-end markers
  - `window-count()` — return the number of open panes
- **Key specs**: A single character (e.g., `"y"`), or a Control chord such as `"C-y"`, `"C-]"`, `"C-|"`, `"C-_"`, or `"C-+"`.
- **Input handling**: Directory Mode bindings run first, then REPL bindings. Otherwise a `bind-key` procedure runs when one is bound. An unbound printable character is inserted.
- **REPL**: Press `Ctrl+x` to open or focus the Guile REPL buffer. If the editor has one pane, ze splits horizontally and places the REPL in the lower pane. Type Scheme after `scheme@(guile-user)>`, press Enter to evaluate, and use `C-p` / `C-n` to cycle history while the cursor is in the input region. Submitted forms run against the file that was focused when the REPL was opened or shown. `(help)` prints usage and examples. Plugin procedures such as `(toggle-comment)`, `(build)`, and `(git-status)` are called from this buffer. The REPL cannot be saved. An existing install needs `~/.ze/plugins/repl.scm` copied in before the REPL works.

#### Minimal examples

Bind a key and set a status message (`~/.ze/plugins/hello.scm`):

```scheme
(display "ze: loaded plugin hello.scm") (newline)

(define (ze-hello)
  (set-editor-status "Hello from ze plugin!"))

;; Use e.g. C-z so it does not override the default C-y previous-window chord
(bind-key "C-z" ze-hello)
```

Override a hook from a plugin (`~/.ze/plugins/hooks.scm`):

```scheme
(define (postSaveHook contents)
  (string-append "Post-save plugin says: wrote "
                 (number->string (string-length contents))
                 " bytes"))
```

See the Hooks section below for the list of available hooks and their return values.

#### Directory Mode

`directory.scm` turns a directory listing into an interactive Directory Mode buffer. After ze loads a directory, it calls `directory-mode-enter!` if that procedure exists. The plugin colors directories and files, expands or collapses subdirectories in place, and binds Enter and `/` with `bind-directory-key!`, so those keys apply only while a listing is focused. An existing install needs `~/.ze/plugins/directory.scm` copied in before Directory Mode works.

#### Guile REPL

`repl.scm` turns `C-x` into a persistent Guile REPL buffer. After ze shows that buffer, it calls `repl-mode-enter!` if that procedure exists. Enter evaluates a complete form against the remembered source buffer, `C-p` / `C-n` cycle history in the input region, and `(help)` prints usage into the transcript. An existing install needs `~/.ze/plugins/repl.scm` copied in before the REPL works.

#### Syntax highlighting plugins

Each language plugin starts with match patterns, then registers the full definition:

```scheme
(syntax-plugin-matches '(".py"))

(register-syntax!
 '((name . "python")
   (match . (".py"))
   (keywords . ("def" "if" "return" "class"))
   (types . ("False" "None" "True"))
   (line-comment . "#")
   (block-comment-start . "'''")
   (block-comment-end . "'''")
   (highlight-numbers . #t)
   (highlight-strings . #t)))
```

`keywords` are colored as primary keywords; `types` are colored as secondary keywords. A `match` pattern that starts with `.` is compared to the filename extension; any other pattern is a substring of the filename. Re-registering the same `name` replaces that language. The REPL can call `register-syntax!` directly without a plugin file.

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
| ----- | ------- |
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

Highlight colors are no longer hard-coded. A theme plugin calls `register-theme!` with a name and a mapping from highlight classes to colors, the same way a syntax plugin registers keywords.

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
| ----- | ------- |
| `name` | Theme name used by `set-theme!` |
| `colors` | Alist of highlight class to color |
| `background` | Optional terminal background color |

Classes: `normal`, `comment`, `multiline-comment`, `keyword`, `type`, `string`, `number`, `match`, and `directory`.

Colors: `black` through `white`, their `bright-` variants, `default`, or an integer palette index from 0 to 255. Palette indexes 0–7 use the standard ANSI colors, 8–15 use the bright colors, and 16–255 use 256-color mode.

Omitted classes use the default foreground. If `multiline-comment` is omitted, it inherits `comment`. An omitted `background` leaves the terminal's default background. An unknown class or invalid color rejects the whole spec and returns `#f`. Re-registering the same `name` replaces that theme. The first registered theme becomes active. The active background is painted across the editor surface and restored to the terminal default on quit.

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

### Guile Hooks

ze supports various Guile hooks for customization:


| Hook Function      | Returns | Description                                  |
| ------------------ | ------- | -------------------------------------------- |
| `preSaveHook`      | string  | Called prior to writing buffer to file       |
| `postSaveHook`     | string  | Called after writing buffer to file          |
| `preDirOpenHook`   | string  | Called prior to opening a directory in ze    |
| `postDirOpenHook`  | string  | Called after opening a directory in ze       |
| `preFileOpenHook`  | string  | Called prior to opening a file into a buffer |
| `postFileOpenHook` | string  | Called after opening a file into a buffer    |


### Templates

`Ctrl+t` prompts for a registered template and inserts it at the end of the current buffer. The shipped Notes and README templates live in `~/.ze/plugins/templates/` and read `~/.ze/templates/notes` and `~/.ze/templates/readme`.

Add a template by creating a new `.scm` file in `~/.ze/plugins/templates/`:

```scheme
(register-template!
 `((name . "Email")
   (key . "e")
   (path . ,(string-append (getenv "HOME") "/.ze/templates/email"))))
```

A generator can return the template text instead of naming a file:

```scheme
(register-template!
 `((name . "Stamp")
   (key . "s")
   (generator . ,(lambda () "Created with ze\n"))))
```

`register-template!` fields:

| Field | Meaning |
| ----- | ------- |
| `name` | Label shown in the template prompt |
| `key` | Selector typed at the prompt |
| `path` | Template file to insert |
| `generator` | Scheme procedure that returns the template text |

Re-registering the same `name` replaces that template.

## Configuration

The main configuration file is `~/.ze/zerc.scm`. This file contains:

- Custom Guile functions and hooks
- Keymap overrides with `bind-key` and `unbind-key`
- Theme selection with `set-theme!`, and extra themes with `register-theme!`
- Status, welcome, and help overrides with `set-status-formatter!`, `set-welcome-message!`, and `set-help-message!`
- Editor behavior customization

## Contributing

Contributions are welcome! Please feel free to submit a Pull Request.

## License

ze is copyright 2018, 2019, 2020, 2024, 2025, 2026 zach wick [zach@zachwick.com](mailto:zach@zachwick.com) and is licensed under the GNU GPLv3 or later. You can find a copy of the GNU GPLv3 included in the project as the file named [LICENSE.txt](LICENSE.txt).

## Author

- **zach wick** - [zach@zachwick.com](mailto:zach@zachwick.com)

## Acknowledgments

- Built with GNU Guile for extensibility
- Inspired by simple, efficient text editors such as [kilo](https://github.com/antirez/kilo).

