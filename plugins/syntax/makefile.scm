(syntax-plugin-matches '(".mk" "Makefile"))

(register-syntax!
 '((name . "Makefile")
   (match . (".mk" "Makefile"))
   (keywords . ("ifeq" "ifneq" "ifdef" "ifndef" "else" "endif" "include"
                "define" "endef" "export" "unexport" "override" "vpath"))
   (types . ("wildcard" "shell" "patsubst" "subst" "foreach" "call" "eval"
             "origin" "flavor"))
   (line-comment . "#")
   (block-comment-start . "")
   (block-comment-end . "")
   (highlight-numbers . #t)
   (highlight-strings . #t)))
