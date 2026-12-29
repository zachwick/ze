;; Alternate theme using the bright ANSI colors. Activate with:
;; (set-theme! "bright")

(register-theme!
 '((name . "bright")
   (colors . ((comment . bright-cyan)
              (multiline-comment . bright-cyan)
              (keyword . bright-yellow)
              (type . bright-green)
              (string . bright-magenta)
              (number . bright-red)
              (match . bright-blue)
              (directory . bright-blue)))))
