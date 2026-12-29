# ze

**ze** - zach's extensible text editor

ze is an extensible text editor that uses GNU Guile as its extension language. It supports running guile code as pre- and post- hooks upon opening a file, opening a directory, or saving a file. Syntax highlighting for C, Python, Ruby, PHP, Rust, APL, Swift, and TypeScript is provided by Guile plugins that load when a matching file is opened.

See [the docs](https://zachwick.github.io/ze/) for more information.

## Features

- **Simple and lightweight**: Minimal text editor with essential functionality
- **Extensible**: Uses GNU Guile for scripting and customization
- **Syntax highlighting**: C, Python, Ruby, PHP, Rust, APL, Swift, and TypeScript via lazy-loaded Guile plugins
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
2. **Set up configuration**:
  ```bash
   mkdir ~/.ze
   cp zerc.scm ~/.ze/
   cp -R templates ~/.ze/templates
  ```
3. **Edit the configuration path**:
  You must edit the path supplied to `scm_c_primitive_load` in the `main` method to match wherever your local `zerc.scm` configuration file is located. A common practice is to copy the example configuration file from the repo into a `.ze` directory in your home directory.
4. **Build and install**:
  ```bash
   make install
  ```

## Usage

### Basic Usage

- Start ze: `ze`
- Open a file: `ze <filename>`

### Default Keybindings

The shipped chords are bound by `~/.ze/plugins/keymap.scm`. Override them from `~/.ze/zerc.scm` or a plugin with `bind-key` and `unbind-key`.

#### Guile Scheme REPL


| Key      | Action      | Description               |
| -------- | ----------- | ------------------------- |
| `Ctrl+x` | Open a REPL | Opens a Guile Scheme REPL |


#### File Operations


| Key      | Action         | Description                                                      |
| -------- | -------------- | ---------------------------------------------------------------- |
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
| `Ctrl+i` | Insert timestamp    | Inserts current timestamp at cursor                     |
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

Open a directory with `ze <directory>` or `Ctrl+o`. The listing is a read-only Directory Mode buffer. Directory names are blue and file names use the default color. Expanded directories show `v`; collapsed directories show `>`.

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
- **Syntax plugins**: Language highlighting lives in `~/.ze/plugins/syntax/*.scm`. At startup ze only reads each file's `(syntax-plugin-matches ...)` form. The rest of the plugin, including keyword lists, loads the first time a matching file is opened.
- **Template plugins**: Templates live in `~/.ze/plugins/templates/*.scm`. Each file calls `register-template!` with a name, a selector key, and either a file path or a Scheme generator.
- **Examples**: `make install` creates `~/.ze/plugins` and copies the example plugins from the repo, including `plugins/syntax/`, `plugins/templates/`, `keymap.scm`, and `directory.scm`. Existing installs need those files copied in before highlighting, Directory Mode, the default keymap, and templates work.
- **API exposed to Scheme** (non-exhaustive):
  - `set-editor-status(string)` — set the status line message
  - `bind-key(key-spec, procedure)` — bind a key to a Scheme procedure
  - `bind-directory-key!(key-spec, procedure)` — bind a key that runs only in a directory listing
  - `unbind-key(key-spec)` — remove a key binding
  - `register-syntax!(spec)` — register or replace a language definition from an alist
  - `syntax-plugin-matches(patterns)` — declare filename patterns for a syntax plugin
  - `list-syntax()` — return registered filetype names
  - `register-template!(spec)` — register or replace a template from an alist
  - `quit!`, `open-prompt!`, `find!`, `open-repl!` — quit, open a path, search, and open the Scheme prompt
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
- **Key specs**: A single character (e.g., `"y"`), or a Control chord such as `"C-y"`, `"C-]"`, `"C-|"`, `"C-_"`, or `"C-+"`.
- **Input handling**: Directory Mode bindings run first. Otherwise a `bind-key` procedure runs when one is bound. An unbound printable character is inserted.
- **REPL**: Press `Ctrl+x` to open a one-line Scheme prompt inside ze to evaluate expressions in the current environment.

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
| `keywords` | Primary keywords, drawn in yellow |
| `types` | Secondary keywords, drawn in green |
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

