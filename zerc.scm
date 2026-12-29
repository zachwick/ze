;; Default chords are loaded from ~/.ze/plugins/keymap.scm before this file.
;; Replace any default with bind-key or unbind-key, for example:
;; (bind-key "C-z" split-vertical!)
;; Directory Mode: Enter opens or toggles a listing entry, / filters names.
;; previous-buffer! has no default key.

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
