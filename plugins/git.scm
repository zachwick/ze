(display "ze: loaded plugin git.scm") (newline)

(define ze-git-branch-cache '())

(define (git-read-head git-dir)
  (let ((head (string-append git-dir "/HEAD")))
    (if (not (file-exists? head))
        #f
        (let ((text (editing-trim-safe (ze-read-file head))))
          (cond ((string-prefix? "ref: refs/heads/" text)
                 (substring text (string-length "ref: refs/heads/")))
                ((string-prefix? "ref: " text)
                 (substring text 5))
                ((> (string-length text) 7)
                 (substring text 0 7))
                ((string=? text "") #f)
                (else text))))))

(define (editing-trim-safe text)
  (let loop ((end (string-length text)))
    (if (and (> end 0)
             (let ((c (string-ref text (- end 1))))
               (or (char=? c #\newline) (char=? c #\return)
                   (char=? c #\space) (char=? c #\tab))))
        (loop (- end 1))
        (substring text 0 end))))

(define (git-dir-for start)
  (let loop ((dir start))
    (let ((dotgit (string-append dir "/.git")))
      (cond ((path-directory? dotgit) dotgit)
            ((file-exists? dotgit)
             (let ((text (editing-trim-safe (ze-read-file dotgit))))
               (if (string-prefix? "gitdir: " text)
                   (let ((target (substring text 8)))
                     (if (char=? (string-ref target 0) #\/)
                         target
                         (string-append dir "/" target)))
                   #f)))
            ((or (string=? dir "/") (string=? dir ".")) #f)
            (else
             (let ((parent (ze-dirname dir)))
               (if (string=? parent dir) #f (loop parent))))))))

(define (git-branch-for-dir dir)
  (let ((cached (assoc dir ze-git-branch-cache)))
    (if cached
        (cdr cached)
        (let* ((git-dir (git-dir-for dir))
               (branch (and git-dir (git-read-head git-dir))))
          (set! ze-git-branch-cache (cons (cons dir branch) ze-git-branch-cache))
          branch))))

(define (git-status-segment)
  (or (git-branch-for-dir (ze-buffer-directory)) ""))

(define (git-repo-root)
  (let ((git-dir (git-dir-for (ze-buffer-directory))))
    (and git-dir
         (if (string-suffix? "/.git" git-dir)
             (substring git-dir 0 (- (string-length git-dir) 5))
             (ze-dirname git-dir)))))

(define (git-refresh)
  (set! ze-git-branch-cache '())
  (refresh-screen!)
  (set-editor-status "Git branch cache cleared"))

(define (git-diff)
  (let ((root (git-repo-root))
        (file (get-filename)))
    (cond ((not root) (set-editor-status "Not inside a Git repository"))
          ((or (not file) (buffer-directory?))
           (set-editor-status "No file to diff"))
          (else
           (let ((dirty (buffer-dirty?))
                 (result (ze-run (list "git" "diff" "--" (ze-absolute-path file)) root #f)))
             (ze-show-output! "git diff" (ze-run-text result))
             (cond ((not (= (car result) 0))
                    (set-editor-status "git diff failed"))
                   (dirty
                    (set-editor-status "Diff shows the saved file only"))))))))

(define (git-status)
  (let ((root (git-repo-root)))
    (if (not root)
        (set-editor-status "Not inside a Git repository")
        (let ((result (ze-run '("git" "status" "--short") root #f)))
          (ze-show-output! "git status" (ze-run-text result))
          (when (not (= (car result) 0))
            (set-editor-status "git status failed"))))))

(define (git-blame)
  (let ((root (git-repo-root))
        (file (get-filename))
        (line (+ 1 (cadr (get-cursor)))))
    (cond ((not root) (set-editor-status "Not inside a Git repository"))
          ((or (not file) (buffer-directory?))
           (set-editor-status "No file to blame"))
          (else
           (let ((result (ze-run (list "git" "blame" "-L"
                                       (string-append (number->string line) ","
                                                      (number->string line))
                                       "--date=short" "--"
                                       (ze-absolute-path file))
                                 root #f)))
             (if (not (= (car result) 0))
                 (set-editor-status "git blame failed")
                 (set-editor-status (git-blame-summary (ze-run-text result)))))))))

(define (git-blame-summary text)
  (let ((line (if (null? (ze-split-lines text)) "" (car (ze-split-lines text)))))
    (cond ((string=? line "") "No blame for this line")
          ((string-contains line ")")
           (let* ((open (string-contains line "("))
                  (close (string-contains line ")"))
                  (inside (if (and open close (> close open))
                              (substring line (+ open 1) close)
                              line)))
             inside))
          (else line))))

(when (defined? 'add-status-segment!)
  (add-status-segment! git-status-segment))
