;; Default highlight colors. Loaded first from ~/.ze/plugins/themes so this
;; theme is active unless zerc.scm or a later plugin calls set-theme!.

(register-theme!
 '((name . "default")
   (colors . ((comment . cyan)
              (multiline-comment . cyan)
              (keyword . yellow)
              (type . green)
              (string . magenta)
              (number . red)
              (match . blue)
              (directory . blue)))))
