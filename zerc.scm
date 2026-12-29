(define notes_template '"/Users/zach/.ze/templates/notes")
(define readme_template '"/Users/zach/.ze/templates/readme")

;; Built-in split/window keys: C-| vertical, C-_ horizontal, C-u next pane, C-y previous pane, C-c close buffer, C-+ close pane, C-] next buffer.
;; Directory Mode: Enter opens or toggles a listing entry, / filters names.
;; previous-buffer! has no default key.
;; Override with e.g. (bind-key "C-z" split-vertical!)

(define ze_config
  (lambda ()
    (display "Loading ze config") (newline)))

(define (preSaveHook contents)
  (number->string (string-length contents)))

(define (postSaveHook contents)
  (string-append (string-append "Wrote " (number->string (string-length contents)) " bytes to file")))

(define (preDirOpenHook dirname)
  (string-append "Opening directory " dirname))

(define (postDirOpenHook numFiles)
  (string-append (number->string numFiles) " files"))

(define (preFileOpenHook filename)
  (string-append "Opening file " filename))

(define (postFileOpenHook contents)
  (string-append (string-append "Read " (number->string (string-length contents)) " bytes from file")))