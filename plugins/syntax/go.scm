(syntax-plugin-matches '(".go"))

(register-syntax!
 '((name . "Go")
   (match . (".go"))
   (keywords . ("break" "case" "chan" "const" "continue" "default" "defer"
                "else" "fallthrough" "for" "func" "go" "goto" "if" "import"
                "interface" "map" "package" "range" "return" "select" "struct"
                "switch" "type" "var"))
   (types . ("bool" "byte" "complex64" "complex128" "error" "float32" "float64"
             "int" "int8" "int16" "int32" "int64" "rune" "string" "uint"
             "uint8" "uint16" "uint32" "uint64" "uintptr" "true" "false"
             "iota" "nil"))
   (line-comment . "//")
   (block-comment-start . "/*")
   (block-comment-end . "*/")
   (highlight-numbers . #t)
   (highlight-strings . #t)))
