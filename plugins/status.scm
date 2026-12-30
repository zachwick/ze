;; Default status bar, welcome line, and startup help. Loaded before zerc.scm
;; so user config and later plugins can replace any of these.

(define ze-status-segments '())

(define (add-status-segment! proc)
  (if (procedure? proc)
      (begin
        (set! ze-status-segments (append ze-status-segments (list proc)))
        #t)
      #f))

(define (ze-status-segment-text)
  (let loop ((rest ze-status-segments) (acc ""))
    (if (null? rest)
        acc
        (let ((piece (catch #t
                       (lambda () ((car rest)))
                       (lambda args #f))))
          (loop (cdr rest)
                (if (and (string? piece) (not (string=? piece "")))
                    (string-append acc " | " piece)
                    acc))))))

(define (ze-default-status)
  (let ((name (or (get-filename) "[No Name]"))
        (lines (buffer-line-count))
        (line (+ 1 (cadr (get-cursor)))))
    (cons (string-append (substring name 0 (min 20 (string-length name)))
                         " - " (number->string lines) " lines "
                         (if (buffer-dirty?) "(modified)" ""))
          (string-append (or (get-filetype) "no ft") " | "
                         (number->string line) "/" (number->string lines)
                         (ze-status-segment-text)))))

(set-status-formatter! ze-default-status)

(set-welcome-message! (string-append "ze -- version " (ze-version)))

(set-help-message!
 "HELP: C-o open | C-w save | C-s search | C-j next error | C-| split V | C-_ split H | C-u/C-y next/prev pane | C-] next buffer | C-c close buffer | C-+ close pane | C-x guile | C-q quit")
