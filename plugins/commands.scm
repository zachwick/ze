;; Helpers shared by later plugins. Loaded before zerc.scm and the other plugins
;; so build, formatter, and Git can call them. Invoke editor actions from the
;; Ctrl+x Guile REPL.

(use-modules (ice-9 textual-ports))

;; ===== Process runner =====

(define (ze-temp-file)
  (let ((tmpl (string-copy "/tmp/ze-XXXXXX")))
    (let ((port (mkstemp! tmpl)))
      (close-port port)
      tmpl)))

(define (ze-write-file path text)
  (let ((port (open-output-file path)))
    (display text port)
    (close-port port)))

(define (ze-read-file path)
  (if (not (file-exists? path))
      ""
      (let ((port (open-input-file path)))
        (let ((text (get-string-all port)))
          (close-port port)
          (if (eof-object? text) "" text)))))

(define (ze-strip-escapes text)
  (let ((len (string-length text))
        (out (open-output-string)))
    (let loop ((i 0) (state 'normal))
      (if (>= i len)
          (get-output-string out)
          (let ((c (string-ref text i)))
            (cond
             ((eq? state 'csi)
              (loop (+ i 1)
                    (if (and (char>=? c #\@) (char<=? c #\~)) 'normal 'csi)))
             ((eq? state 'esc)
              (loop (+ i 1) (if (char=? c #\[) 'csi 'normal)))
             ((char=? c #\esc)
              (loop (+ i 1) 'esc))
             ((char=? c #\return)
              (loop (+ i 1) 'normal))
             (else
              (write-char c out)
              (loop (+ i 1) 'normal))))))))

(define (ze-run argv cwd stdin-text)
  (let* ((in-path (if stdin-text
                      (let ((path (ze-temp-file)))
                        (ze-write-file path stdin-text)
                        path)
                      "/dev/null"))
         (out-path (ze-temp-file))
         (err-path (ze-temp-file))
         (pid (primitive-fork)))
    (if (= pid 0)
        (catch #t
          (lambda ()
            (when cwd (chdir cwd))
            (let ((in (open-fdes in-path O_RDONLY))
                  (out (open-fdes out-path (logior O_WRONLY O_CREAT O_TRUNC) #o644))
                  (err (open-fdes err-path (logior O_WRONLY O_CREAT O_TRUNC) #o644)))
              (dup2 in 0)
              (dup2 out 1)
              (dup2 err 2)
              (close-fdes in)
              (close-fdes out)
              (close-fdes err))
            (apply execlp (car argv) argv)
            (primitive-_exit 127))
          (lambda args
            (primitive-_exit 127)))
        (let* ((status (cdr (waitpid pid)))
               (code (or (status:exit-val status) 1))
               (out (ze-read-file out-path))
               (err (ze-read-file err-path)))
          (delete-file out-path)
          (delete-file err-path)
          (when stdin-text (delete-file in-path))
          (list code (ze-strip-escapes out) (ze-strip-escapes err))))))

(define (ze-run-text result)
  (let ((out (cadr result))
        (err (caddr result)))
    (string-append out
                   (if (and (> (string-length out) 0)
                            (not (char=? (string-ref out (- (string-length out) 1)) #\newline))
                            (> (string-length err) 0))
                       "\n"
                       "")
                   err)))

;; ===== Output viewer =====

(define ze-output-path #f)

(define (ze-output-file)
  (when (not ze-output-path)
    (set! ze-output-path (ze-temp-file)))
  ze-output-path)

(define (ze-split-lines text)
  (if (string=? text "")
      '()
      (let ((len (string-length text)))
        (let loop ((start 0) (i 0) (acc '()))
          (cond ((>= i len)
                 (reverse (if (= start len) acc (cons (substring text start len) acc))))
                ((char=? (string-ref text i) #\newline)
                 (loop (+ i 1) (+ i 1) (cons (substring text start i) acc)))
                (else
                 (loop start (+ i 1) acc)))))))

(define (ze-replace-buffer! text)
  (let ((n (buffer-line-count)))
    (let loop ((i (- n 1)))
      (when (>= i 0)
        (delete-line! i)
        (loop (- i 1)))))
  (let loop ((i 0) (lines (ze-split-lines text)))
    (unless (null? lines)
      (insert-line! i (car lines))
      (loop (+ i 1) (cdr lines))))
  (set-cursor! 0 0)
  (set-buffer-dirty! #f))

(define (ze-show-output! title text)
  (if (and (defined? 'repl-append-output!)
           (or (buffer-repl?) (repl-visible?)))
      (let ((restore (not (buffer-repl?))))
        (when restore
          (focus-repl!))
        (repl-append-output! title text)
        (when restore
          (previous-window!)))
      (let ((path (ze-output-file))
            (body (if (string=? text "") "(no output)\n" text))
            (already-split (> (window-count) 1))
            (source (get-filename)))
        (ze-write-file path (string-append title "\n\n" body))
        (if (and (get-filename) (string=? (get-filename) path))
            (ze-replace-buffer! (ze-read-file path))
            (begin
              (split-vertical!)
              (when (and already-split
                         source
                         (get-filename)
                         (string=? (get-filename) source))
                (next-window!))
              (open-file! path)
              (if (and (get-filename) (string=? (get-filename) path))
                  (ze-replace-buffer! (ze-read-file path))
                  (set-editor-status "Could not open command output"))))
        (refresh-screen!))))

(define (ze-dirname path)
  (let ((trimmed (if (and (> (string-length path) 1)
                          (char=? (string-ref path (- (string-length path) 1)) #\/))
                     (substring path 0 (- (string-length path) 1))
                     path)))
    (let loop ((i (- (string-length trimmed) 1)))
      (cond ((< i 0) ".")
            ((char=? (string-ref trimmed i) #\/)
             (if (= i 0) "/" (substring trimmed 0 i)))
            (else (loop (- i 1)))))))

(define (ze-absolute-path path)
  (cond ((string=? path "") (getcwd))
        ((char=? (string-ref path 0) #\/) path)
        (else (string-append (getcwd) "/" path))))

(define (ze-buffer-directory)
  (let ((name (get-filename)))
    (cond ((not name) (getcwd))
          ((path-directory? name) (ze-absolute-path name))
          (else (ze-dirname (ze-absolute-path name))))))
