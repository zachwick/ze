(syntax-plugin-matches '(".toml"))

(register-syntax!
 '((name . "TOML")
   (match . (".toml"))
   (keywords . ("true" "false"))
   (types . ())
   (line-comment . "#")
   (block-comment-start . "")
   (block-comment-end . "")
   (highlight-numbers . #t)
   (highlight-strings . #t)))
