(display "ze: loaded plugin editing.scm") (newline)

;; Default indentation when the buffer does not show a clear style.
(define ze-indent-width 4)

(define (editing-refuse-directory)
  (if (buffer-directory?)
      (begin
        (set-editor-status "Directory listing is read-only")
        #t)
      #f))

(define (editing-leading-ws line)
  (let ((len (string-length line)))
    (let loop ((i 0))
      (if (or (>= i len)
              (not (or (char=? (string-ref line i) #\space)
                       (char=? (string-ref line i) #\tab))))
          (substring line 0 i)
          (loop (+ i 1))))))

(define (editing-trim-right line)
  (let loop ((i (- (string-length line) 1)))
    (if (< i 0)
        ""
        (let ((c (string-ref line i)))
          (if (or (char=? c #\space) (char=? c #\tab))
              (loop (- i 1))
              (substring line 0 (+ i 1)))))))

(define (editing-trim line)
  (let* ((right (editing-trim-right line))
         (len (string-length right)))
    (let loop ((i 0))
      (if (or (>= i len)
              (not (or (char=? (string-ref right i) #\space)
                       (char=? (string-ref right i) #\tab))))
          (substring right i len)
          (loop (+ i 1))))))

(define (editing-detect-indent)
  (let ((n (buffer-line-count)))
    (let loop ((i 0) (tabs #f) (width 0))
      (if (>= i n)
          (cons tabs (if (> width 0) width ze-indent-width))
          (let* ((line (or (get-line i) ""))
                 (ws (editing-leading-ws line)))
            (cond ((and (> (string-length ws) 0)
                        (char=? (string-ref ws 0) #\tab))
                   (loop (+ i 1) #t width))
                  ((> (string-length ws) 0)
                   (let ((w (string-length ws)))
                     (loop (+ i 1) tabs (if (or (= width 0) (< w width)) w width))))
                  (else
                   (loop (+ i 1) tabs width))))))))

(define (editing-indent-unit)
  (let ((style (editing-detect-indent)))
    (if (car style)
        "\t"
        (make-string (cdr style) #\space))))

(define (editing-filetype)
  (string-downcase (or (get-filetype) "")))

(define (editing-makefile?)
  (string=? (editing-filetype) "makefile"))

(define (editing-colon-indent?)
  (let ((ft (editing-filetype)))
    (or (string=? ft "python") (string=? ft "yaml"))))

(define (editing-extra-indent line)
  (let ((trimmed (editing-trim-right line)))
    (if (= (string-length trimmed) 0)
        ""
        (let ((last (string-ref trimmed (- (string-length trimmed) 1))))
          (if (or (char=? last #\{) (char=? last #\[) (char=? last #\()
                  (and (editing-colon-indent?) (char=? last #\:)))
              (editing-indent-unit)
              "")))))

(define (editing-newline)
  (if (editing-refuse-directory)
      #f
      (let* ((pos (get-cursor))
             (x (car pos))
             (y (cadr pos)))
        (if (or (= x 0) (>= y (buffer-line-count)))
            (insert-newline!)
            (let* ((line (or (get-line y) ""))
                   (indent (string-append (editing-leading-ws line)
                                          (editing-extra-indent line))))
              (insert-newline!)
              (when (> (string-length indent) 0)
                (insert-text! indent))))
        (refresh-screen!))))

(define (editing-tab)
  (if (editing-refuse-directory)
      #f
      (begin
        (if (editing-makefile?)
            (insert-char! "\t")
            (insert-text! (editing-indent-unit)))
        (refresh-screen!))))

(define (editing-line-commented? text marker)
  (string-prefix? marker (editing-trim text)))

(define (editing-uncomment-line line marker)
  (let* ((ws (editing-leading-ws line))
         (rest (substring line (string-length ws))))
    (if (not (string-prefix? marker rest))
        line
        (let* ((after (substring rest (string-length marker)))
               (body (if (and (> (string-length after) 0)
                              (char=? (string-ref after 0) #\space))
                         (substring after 1)
                         after)))
          (string-append ws body)))))

(define (editing-comment-line line marker)
  (let ((ws (editing-leading-ws line)))
    (string-append ws marker " " (substring line (string-length ws)))))

(define (editing-block-wrapped? line start end)
  (let ((trimmed (editing-trim line)))
    (and (>= (string-length trimmed) (+ (string-length start) (string-length end)))
         (string-prefix? start trimmed)
         (string-suffix? end trimmed))))

(define (editing-unwrap-block line start end)
  (let* ((ws (editing-leading-ws line))
         (trimmed (editing-trim line))
         (inner (substring trimmed (string-length start)
                           (- (string-length trimmed) (string-length end))))
         (body (editing-trim inner)))
    (string-append ws body)))

(define (editing-wrap-block line start end)
  (let ((ws (editing-leading-ws line))
        (body (substring line (string-length (editing-leading-ws line)))))
    (string-append ws start " " body " " end)))

(define (toggle-comment)
  (if (editing-refuse-directory)
      #f
      (let ((markers (get-comment-markers))
            (y (cadr (get-cursor))))
        (cond
         ((or (not markers) (>= y (buffer-line-count)))
          (set-editor-status "No comment syntax for this buffer"))
         (else
          (let* ((line-marker (car markers))
                 (block-start (cadr markers))
                 (block-end (caddr markers))
                 (line (or (get-line y) ""))
                 (use-line (and (string? line-marker)
                                (or (not (string? block-start))
                                    (not (string=? line-marker block-start))))))
            (cond
             (use-line
              (set-line! y (if (editing-line-commented? line line-marker)
                               (editing-uncomment-line line line-marker)
                               (editing-comment-line line line-marker))))
             ((and (string? block-start) (string? block-end))
              (set-line! y (if (editing-block-wrapped? line block-start block-end)
                               (editing-unwrap-block line block-start block-end)
                               (editing-wrap-block line block-start block-end))))
             (else
              (set-editor-status "No comment syntax for this buffer")))
            (refresh-screen!)))))))

(define (duplicate-line)
  (if (editing-refuse-directory)
      #f
      (let ((y (cadr (get-cursor))))
        (if (>= y (buffer-line-count))
            (set-editor-status "No line to duplicate")
            (begin
              (insert-line! (+ y 1) (or (get-line y) ""))
              (set-cursor! (car (get-cursor)) (+ y 1))
              (refresh-screen!))))))

(define (move-line-up)
  (if (editing-refuse-directory)
      #f
      (let ((y (cadr (get-cursor))))
        (if (or (<= y 0) (>= y (buffer-line-count)))
            (set-editor-status "Cannot move line up")
            (let ((current (or (get-line y) ""))
                  (above (or (get-line (- y 1)) "")))
              (set-line! (- y 1) current)
              (set-line! y above)
              (set-cursor! (car (get-cursor)) (- y 1))
              (refresh-screen!))))))

(define (move-line-down)
  (if (editing-refuse-directory)
      #f
      (let ((y (cadr (get-cursor))))
        (if (>= (+ y 1) (buffer-line-count))
            (set-editor-status "Cannot move line down")
            (let ((current (or (get-line y) ""))
                  (below (or (get-line (+ y 1)) "")))
              (set-line! y below)
              (set-line! (+ y 1) current)
              (set-cursor! (car (get-cursor)) (+ y 1))
              (refresh-screen!))))))

(define (join-lines)
  (if (editing-refuse-directory)
      #f
      (let ((y (cadr (get-cursor))))
        (if (>= (+ y 1) (buffer-line-count))
            (set-editor-status "No following line to join")
            (let* ((current (editing-trim-right (or (get-line y) "")))
                   (next (editing-trim (or (get-line (+ y 1)) "")))
                   (joined (if (or (string=? current "") (string=? next ""))
                               (string-append current next)
                               (string-append current " " next))))
              (set-line! y joined)
              (delete-line! (+ y 1))
              (set-cursor! (string-length current) y)
              (refresh-screen!))))))

(define (indent-line)
  (if (editing-refuse-directory)
      #f
      (let ((y (cadr (get-cursor))))
        (if (>= y (buffer-line-count))
            (set-editor-status "No line to indent")
            (let ((unit (if (editing-makefile?) "\t" (editing-indent-unit))))
              (set-line! y (string-append unit (or (get-line y) "")))
              (set-cursor! (+ (car (get-cursor)) (string-length unit)) y)
              (refresh-screen!))))))

(define (dedent-line)
  (if (editing-refuse-directory)
      #f
      (let ((y (cadr (get-cursor))))
        (if (>= y (buffer-line-count))
            (set-editor-status "No line to dedent")
            (let* ((line (or (get-line y) ""))
                   (unit (if (editing-makefile?) "\t" (editing-indent-unit)))
                   (removed
                    (cond ((string-prefix? unit line) (string-length unit))
                          ((and (> (string-length line) 0)
                                (char=? (string-ref line 0) #\tab))
                           1)
                          (else
                           (let loop ((i 0))
                             (if (or (>= i (string-length line))
                                     (>= i (string-length unit))
                                     (not (char=? (string-ref line i) #\space)))
                                 i
                                 (loop (+ i 1))))))))
              (if (= removed 0)
                  (set-editor-status "Line is not indented")
                  (begin
                    (set-line! y (substring line removed))
                    (set-cursor! (max 0 (- (car (get-cursor)) removed)) y)
                    (refresh-screen!))))))))

(bind-key "\r" editing-newline)
(bind-key "\t" editing-tab)
