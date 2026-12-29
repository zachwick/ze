(syntax-plugin-matches '(".ts" ".tsx"))

(register-syntax!
 '((name . "TypeScript")
   (match . (".ts" ".tsx"))
   (keywords . ("abstract" "any" "as" "async" "await" "boolean" "break" "case" "catch" "class"
                "const" "constructor" "continue" "debugger" "declare" "default" "delete" "do"
                "else" "enum" "export" "extends" "false" "finally" "for" "from" "function"
                "get" "if" "implements" "import" "in" "instanceof" "interface" "let" "module"
                "namespace" "new" "null" "number" "of" "package" "private" "protected" "public"
                "return" "set" "static" "string" "super" "switch" "symbol" "this" "throw"
                "true" "try" "type" "typeof" "undefined" "var" "void" "while" "with" "yield"))
   (types . ("Array" "Boolean" "Date" "Error" "Function" "JSON" "Math" "Number"
             "Object" "Promise" "Proxy" "RegExp" "Set" "String" "Symbol" "TypeError"
             "URIError" "WeakMap" "WeakSet" "console" "document" "window" "global"
             "process" "require" "module" "exports" "__dirname" "__filename"))
   (line-comment . "//")
   (block-comment-start . "/*")
   (block-comment-end . "*/")
   (highlight-numbers . #t)
   (highlight-strings . #t)))
