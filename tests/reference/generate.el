;;; generate.el --- Reference results from progcalc.el -*- lexical-binding: t -*-

;; Usage: emacs --batch -l generate.el PROGCALC-EL EXPRESSIONS > integer.tsv
;;
;; Each line of EXPRESSIONS is an input base, a space, and an expression;
;; blank lines and lines starting with # are skipped.  Every expression is
;; evaluated in each word size, unsigned and signed, with the variables
;; below.  An output line is tab-separated: base, bits, u or s, the
;; expression, then the value in hex and its flags, or "error".

(load (expand-file-name (nth 0 command-line-args-left)) nil t)

(defconst reference-variables '(("mask" . #xFF00) ("x" . 5)))
(defconst reference-ans 42)
(defconst reference-pin #x1234)

(defun reference-result (expression radix bits signed)
  (condition-case nil
      (let* ((parsed (progcalc--parse expression radix))
             (result (progcalc--eval (cdr parsed) bits signed reference-variables
                                     reference-ans reference-pin))
             (flags (sort (mapcar #'symbol-name (cdr result)) #'string<)))
        (format "%X\t%s" (car result) (if flags (string-join flags ",") "-")))
    (progcalc-error "error")))

(with-temp-buffer
  (insert-file-contents (nth 1 command-line-args-left))
  (dolist (line (split-string (buffer-string) "\n"))
    (unless (or (string-blank-p line) (string-prefix-p "#" line))
      (let ((radix (string-to-number (car (split-string line " "))))
            (expression (substring line (1+ (string-search " " line)))))
        (dolist (bits '(8 16 32 64))
          (dolist (signed '(nil t))
            (princ (format "%d\t%d\t%s\t%s\t%s\n" radix bits (if signed "s" "u") expression
                           (reference-result expression radix bits signed)))))))))
