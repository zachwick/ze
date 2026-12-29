;; Default status bar, welcome line, and startup help. Loaded before zerc.scm
;; so user config and later plugins can replace any of these.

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

(set-help-message!
 "HELP: C-o open | C-w save | C-s search | C-| split V | C-_ split H | C-u/C-y next/prev pane | C-] next buffer | C-c close buffer | C-+ close pane | C-x guile | C-q quit")
