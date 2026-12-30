(syntax-plugin-matches '(".java"))

(register-syntax!
 '((name . "Java")
   (match . (".java"))
   (keywords . ("abstract" "assert" "break" "case" "catch" "class" "const"
                "continue" "default" "do" "else" "enum" "extends" "final"
                "finally" "for" "goto" "if" "implements" "import" "instanceof"
                "interface" "native" "new" "package" "private" "protected"
                "public" "return" "static" "strictfp" "super" "switch"
                "synchronized" "this" "throw" "throws" "transient" "try"
                "void" "volatile" "while" "true" "false" "null"))
   (types . ("boolean" "byte" "char" "double" "float" "int" "long" "short"
             "String" "Object" "Integer" "Boolean" "List" "Map" "Set"))
   (line-comment . "//")
   (block-comment-start . "/*")
   (block-comment-end . "*/")
   (highlight-numbers . #t)
   (highlight-strings . #t)))
