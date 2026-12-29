(syntax-plugin-matches '(".rs"))

(register-syntax!
 '((name . "Rust")
   (match . (".rs"))
   (keywords . ("_" "abstract" "alignof" "as" "become" "box" "break" "const" "continue"
                "crate" "do" "else" "enum" "extern" "false" "final" "fn" "for" "if"
                "impl" "in" "let" "loop" "macro" "match" "mod" "move" "mut" "offset"
                "override" "priv" "proc" "pub" "pure" "ref" "return" "Self" "self"
                "sizeof" "static" "struct" "super" "trait" "true" "type" "typeof" "unsafe"
                "unsized" "use" "virtual" "where" "while" "yield"))
   (types . ("derive" "println!" "Some" "unwrap()" "value_of()" "next()" "to_string()"))
   (line-comment . "//")
   (block-comment-start . "/*")
   (block-comment-end . "*/")
   (highlight-numbers . #t)
   (highlight-strings . #t)))
