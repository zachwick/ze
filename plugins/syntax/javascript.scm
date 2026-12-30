(syntax-plugin-matches '(".js" ".jsx" ".mjs" ".cjs"))

(register-syntax!
 '((name . "JavaScript")
   (match . (".js" ".jsx" ".mjs" ".cjs"))
   (keywords . ("async" "await" "break" "case" "catch" "class" "const" "continue"
                "debugger" "default" "delete" "do" "else" "export" "extends"
                "false" "finally" "for" "from" "function" "get" "if" "import"
                "in" "instanceof" "let" "new" "null" "of" "return" "set" "static"
                "super" "switch" "this" "throw" "true" "try" "typeof" "var"
                "void" "while" "with" "yield"))
   (types . ("Array" "Boolean" "Date" "Error" "Function" "JSON" "Math" "Number"
             "Object" "Promise" "RegExp" "Set" "String" "Symbol" "console"
             "document" "window" "globalThis" "undefined"))
   (line-comment . "//")
   (block-comment-start . "/*")
   (block-comment-end . "*/")
   (highlight-numbers . #t)
   (highlight-strings . #t)))
