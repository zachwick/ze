;; Low-contrast Zenburn highlight colors for a dark terminal. Activate with:
;; (set-theme! "zenburn")
;;
;; Palette indexes approximate the classic Zenburn colors:
;;   background #3f3f3f, normal #dcdccc, comment #7f9f7f, keyword #f0dfaf,
;;   type #8cd0d3, string #cc9393, number #dca3a3, match #d0bf8f,
;;   directory #94bff3.

(register-theme!
 '((name . "zenburn")
   (background . 237)
   (colors . ((normal . 188)
              (comment . 108)
              (multiline-comment . 108)
              (keyword . 223)
              (type . 116)
              (string . 174)
              (number . 181)
              (match . 180)
              (directory . 111)))))
