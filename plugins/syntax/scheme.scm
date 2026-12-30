(syntax-plugin-matches '(".scm" ".ss"))

(register-syntax!
 '((name . "Scheme")
   (match . (".scm" ".ss"))
   (keywords . ("define" "define-public" "lambda" "if" "cond" "else" "case" "when"
                "unless" "let" "let*" "letrec" "letrec*" "begin" "set!" "and" "or"
                "quote" "quasiquote" "unquote" "do" "delay" "force"))
   (types . ("boolean?" "char?" "list?" "null?" "number?" "pair?" "procedure?"
             "string?" "symbol?" "vector?" "eof-object?"))
   (line-comment . ";")
   (block-comment-start . "#|")
   (block-comment-end . "|#")
   (highlight-numbers . #t)
   (highlight-strings . #f)))
