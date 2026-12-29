(syntax-plugin-matches '(".c" ".h" ".cpp"))

(register-syntax!
 '((name . "c")
   (match . (".c" ".h" ".cpp"))
   (keywords . ("switch" "if" "while" "for" "break" "continue" "return" "else"
                "struct" "union" "typedef" "static" "enum" "class" "case" "NULL"))
   (types . ("int" "long" "double" "float" "char" "unsigned" "signed"
             "void" "#define" "#include"))
   (line-comment . "//")
   (block-comment-start . "/*")
   (block-comment-end . "*/")
   (highlight-numbers . #t)
   (highlight-strings . #t)))
