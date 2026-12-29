(syntax-plugin-matches '(".py"))

(register-syntax!
 '((name . "python")
   (match . (".py"))
   (keywords . ("and" "as" "assert" "break" "class" "continue" "def" "del" "elif"
                "else" "except" "finally" "for" "from" "global" "if" "import" "in"
                "is" "lambda" "nonlocal" "not" "or" "pass" "raise" "return" "try"
                "while" "with" "yield"))
   (types . ("False" "None" "True"))
   (line-comment . "#")
   (block-comment-start . "'''")
   (block-comment-end . "'''")
   (highlight-numbers . #t)
   (highlight-strings . #t)))
