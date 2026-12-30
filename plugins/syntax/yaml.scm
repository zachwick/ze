(syntax-plugin-matches '(".yml" ".yaml"))

(register-syntax!
 '((name . "YAML")
   (match . (".yml" ".yaml"))
   (keywords . ("true" "false" "null" "yes" "no" "on" "off"))
   (types . ())
   (line-comment . "#")
   (block-comment-start . "")
   (block-comment-end . "")
   (highlight-numbers . #t)
   (highlight-strings . #f)))
