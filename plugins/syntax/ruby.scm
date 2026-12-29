(syntax-plugin-matches '(".rb" ".erb"))

(register-syntax!
 '((name . "ruby")
   (match . (".rb" ".erb"))
   (keywords . ("alias" "and" "begin" "break" "case" "class" "def" "defined?" "do"
                "else" "elsif" "end" "ensure" "false" "for" "if" "in" "module" "next"
                "nil" "not" "or" "redo" "rescue" "retry" "return" "self" "super" "then"
                "true" "undef" "unless" "until" "when" "while" "yield"))
   (types . ("__ENCODING__" "__LINE__" "__FILE__" "BEGIN" "END"))
   (line-comment . "#")
   (block-comment-start . "=begin")
   (block-comment-end . "=end")
   (highlight-numbers . #t)
   (highlight-strings . #t)))
