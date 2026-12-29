(syntax-plugin-matches '(".apl"))

(register-syntax!
 '((name . "APL")
   (match . (".apl"))
   (keywords . ("Public" "Shared"))
   (types . (":Class" ":Access" ":For" ":In" ":EndFor" ":If" ":AndIf" ":EndIf"
             ":EndClass"))
   (line-comment . "⍝")
   (block-comment-start . "⍝")
   (block-comment-end . "⍝")
   (highlight-numbers . #t)
   (highlight-strings . #t)))
