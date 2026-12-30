(syntax-plugin-matches '(".sh" ".bash"))

(register-syntax!
 '((name . "Shell")
   (match . (".sh" ".bash"))
   (keywords . ("if" "then" "else" "elif" "fi" "for" "while" "until" "do" "done"
                "case" "esac" "in" "function" "select" "time" "coproc" "return"
                "exit" "break" "continue" "export" "local" "readonly" "shift"
                "unset"))
   (types . ("echo" "printf" "read" "cd" "pwd" "test" "true" "false" "source"
             "alias" "eval" "exec" "trap" "wait"))
   (line-comment . "#")
   (block-comment-start . "")
   (block-comment-end . "")
   (highlight-numbers . #t)
   (highlight-strings . #t)))
