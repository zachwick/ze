(syntax-plugin-matches '(".json"))

(register-syntax!
 '((name . "JSON")
   (match . (".json"))
   (keywords . ("true" "false" "null"))
   (types . ())
   (line-comment . "")
   (block-comment-start . "")
   (block-comment-end . "")
   (highlight-numbers . #t)
   (highlight-strings . #t)))
