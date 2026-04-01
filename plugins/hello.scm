(display "ze: loaded plugin hello.scm") (newline)

;; Example: define a command that can be invoked from Guile REPL inside ze
(define (ze-hello)
  (set-editor-status "Hello from ze plugin!"))

;; Bind Ctrl-z to our hello command (C-y is reserved for previous-window)
(bind-key "C-z" ze-hello)


