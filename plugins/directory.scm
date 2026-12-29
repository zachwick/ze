(display "ze: loaded plugin directory.scm") (newline)

;; Accordion tree for the focused directory listing.
;; Node: (name path directory? expanded children)
(define directory-root "")
(define directory-tree '())
(define directory-filter-text "")
(define directory-visible '())

(define (directory-status)
  (if (string=? directory-filter-text "")
      (set-editor-status "Enter open | / filter")
      (set-editor-status (string-append "Filter: " directory-filter-text))))

(define (directory-join dir name)
  (cond ((string=? dir "/") (string-append "/" name))
        ((and (> (string-length dir) 0)
              (char=? (string-ref dir (- (string-length dir) 1)) #\/))
         (string-append dir name))
        (else (string-append dir "/" name))))

(define (directory-node-name node) (car node))
(define (directory-node-path node) (cadr node))
(define (directory-node-dir? node) (caddr node))
(define (directory-node-expanded? node) (cadddr node))
(define (directory-node-children node) (car (cddddr node)))

(define (directory-make-node name path dir?)
  (list name path dir? #f '()))

(define (directory-set-expanded node expanded children)
  (list (directory-node-name node)
        (directory-node-path node)
        (directory-node-dir? node)
        expanded
        children))

(define (directory-list-names dir omit-dots?)
  (let ((stream (opendir dir)))
    (if (not stream)
        '()
        (let loop ((acc '()))
          (let ((name (readdir stream)))
            (if (eof-object? name)
                (begin
                  (closedir stream)
                  (sort acc string<?))
                (if (and omit-dots?
                         (or (string=? name ".") (string=? name "..")))
                    (loop acc)
                    (loop (cons name acc)))))))))

(define (directory-nodes-from-names dir names)
  (map (lambda (name)
         (let ((path (directory-join dir name)))
           (directory-make-node name path (path-directory? path))))
       names))

(define (directory-snapshot-names)
  (let ((n (buffer-line-count)))
    (let loop ((i 0) (acc '()))
      (if (>= i n)
          (reverse acc)
          (loop (+ i 1) (cons (or (get-line i) "") acc))))))

(define (directory-name-matches? name)
  (or (string=? directory-filter-text "")
      (string-contains name directory-filter-text)))

(define (directory-node-visible? node)
  (or (string=? (directory-node-name node) ".")
      (string=? (directory-node-name node) "..")
      (directory-name-matches? (directory-node-name node))
      (let loop ((kids (directory-node-children node)))
        (cond ((null? kids) #f)
              ((directory-node-visible? (car kids)) #t)
              (else (loop (cdr kids)))))))

(define (directory-child-match? node)
  (let loop ((kids (directory-node-children node)))
    (cond ((null? kids) #f)
          ((directory-node-visible? (car kids)) #t)
          (else (loop (cdr kids))))))

(define (directory-display-line depth node expanded?)
  (string-append
   (make-string (* 2 depth) #\space)
   (if (directory-node-dir? node)
       (if expanded? "v " "> ")
       "")
   (directory-node-name node)))

(define (directory-flatten nodes depth filter-expand?)
  (let loop ((rest nodes) (acc '()))
    (if (null? rest)
        (reverse acc)
        (let* ((node (car rest))
               (visible (or (not filter-expand?) (directory-node-visible? node)))
               (expanded (and (directory-node-dir? node)
                              (or (directory-node-expanded? node)
                                  (and filter-expand?
                                       (directory-child-match? node))))))
          (if (not visible)
              (loop (cdr rest) acc)
              (let ((row (list (directory-node-path node)
                               (directory-node-name node)
                               (directory-node-dir? node)
                               depth
                               expanded
                               (directory-display-line depth node expanded))))
                (loop (cdr rest)
                      (if (and (directory-node-dir? node) expanded)
                          (append (reverse (directory-flatten
                                            (directory-node-children node)
                                            (+ depth 1)
                                            filter-expand?))
                                  (cons row acc))
                          (cons row acc)))))))))

(define (directory-visible-path row) (car row))
(define (directory-visible-name row) (cadr row))
(define (directory-visible-dir? row) (caddr row))
(define (directory-visible-text row) (car (cddddr (cdr row))))

(define (directory-clear-buffer!)
  (let ((n (buffer-line-count)))
    (let loop ((i (- n 1)))
      (when (>= i 0)
        (delete-line! i)
        (loop (- i 1))))))

(define (directory-write-rows! rows)
  (directory-clear-buffer!)
  (let loop ((i 0) (rest rows))
    (unless (null? rest)
      (insert-line! i (directory-visible-text (car rest)))
      (set-line-kind! i (if (directory-visible-dir? (car rest)) "directory" "file"))
      (loop (+ i 1) (cdr rest)))))

(define (directory-cursor-line)
  (car (cdr (get-cursor))))

(define (directory-selected-path)
  (let ((line (directory-cursor-line)))
    (if (or (< line 0) (>= line (length directory-visible)))
        #f
        (directory-visible-path (list-ref directory-visible line)))))

(define (directory-index-of-path path)
  (let loop ((i 0) (rest directory-visible))
    (cond ((null? rest) #f)
          ((string=? (directory-visible-path (car rest)) path) i)
          (else (loop (+ i 1) (cdr rest))))))

(define (directory-render! preferred-path)
  (let ((filter-expand? (not (string=? directory-filter-text ""))))
    (set! directory-visible
          (directory-flatten directory-tree 0 filter-expand?))
    (directory-write-rows! directory-visible)
    (let ((idx (and preferred-path (directory-index-of-path preferred-path))))
      (set-cursor! 0 (or idx 0)))
    (set-buffer-dirty! #f)
    (directory-status)
    (refresh-screen!)))

(define (directory-update-node nodes path updater)
  (map (lambda (node)
         (cond ((string=? (directory-node-path node) path)
                (updater node))
               ((directory-node-dir? node)
                (directory-set-expanded
                 node
                 (directory-node-expanded? node)
                 (directory-update-node (directory-node-children node) path updater)))
               (else node)))
       nodes))

(define (directory-find-node nodes path)
  (let loop ((rest nodes))
    (cond ((null? rest) #f)
          ((string=? (directory-node-path (car rest)) path) (car rest))
          ((directory-node-dir? (car rest))
           (or (directory-find-node (directory-node-children (car rest)) path)
               (loop (cdr rest))))
          (else (loop (cdr rest))))))

(define (directory-load-children node)
  (directory-nodes-from-names
   (directory-node-path node)
   (directory-list-names (directory-node-path node) #t)))

(define (directory-load-descendants nodes)
  (map (lambda (node)
         (if (and (directory-node-dir? node)
                  (not (or (string=? (directory-node-name node) ".")
                           (string=? (directory-node-name node) ".."))))
             (let ((children (if (null? (directory-node-children node))
                                 (directory-load-children node)
                                 (directory-node-children node))))
               (directory-set-expanded
                node
                (directory-node-expanded? node)
                (directory-load-descendants children)))
             node))
       nodes))

(define (directory-toggle! path)
  (let ((node (directory-find-node directory-tree path)))
    (if (or (not node) (not (directory-node-dir? node)))
        (directory-status)
        (let* ((expanding (not (directory-node-expanded? node)))
               (children (if expanding
                             (if (null? (directory-node-children node))
                                 (directory-load-children node)
                                 (directory-node-children node))
                             (directory-node-children node))))
          (set! directory-tree
                (directory-update-node
                 directory-tree
                 path
                 (lambda (current)
                   (directory-set-expanded current expanding children))))
          (directory-render! path)))))

(define (directory-mode-enter!)
  (let ((dir (or (get-filename) "")))
    (set! directory-root dir)
    (set! directory-filter-text "")
    (set! directory-tree
          (directory-nodes-from-names dir (directory-snapshot-names)))
    (directory-render! #f)))

(define (directory-open-selected)
  (let ((line (directory-cursor-line)))
    (if (or (< line 0) (>= line (length directory-visible)))
        (set-editor-status "No directory entry selected")
        (let* ((row (list-ref directory-visible line))
               (name (directory-visible-name row))
               (path (directory-visible-path row)))
          (cond ((string=? name ".")
                 (open-directory-here! directory-root))
                ((string=? name "..")
                 (open-directory-here! (directory-join directory-root "..")))
                ((directory-visible-dir? row)
                 (directory-toggle! path))
                (else
                 (open-file! path)))))))

(define (directory-filter)
  (let ((resp (prompt "Filter: %s"))
        (selected (directory-selected-path)))
    (if (not resp)
        (directory-status)
        (begin
          (set! directory-filter-text resp)
          (when (not (string=? resp ""))
            (set! directory-tree (directory-load-descendants directory-tree)))
          (directory-render! selected)))))

(bind-directory-key! "\r" directory-open-selected)
(bind-directory-key! "/" directory-filter)
