(syntax-plugin-matches '(".md" ".markdown"))

(register-syntax!
 '((name . "Markdown")
   (match . (".md" ".markdown"))
   (keywords . ())
   (types . ())
   (line-comment . "")
   (block-comment-start . "<!--")
   (block-comment-end . "-->")
   (highlight-numbers . #f)
   (highlight-strings . #f)))
