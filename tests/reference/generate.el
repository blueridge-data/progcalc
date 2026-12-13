;;; generate.el --- Reference results from progcalc.el -*- lexical-binding: t -*-

;; Usage: emacs --batch -l generate.el PROGCALC-EL EXPRESSIONS MODE > OUTPUT
;;
;; Each line of EXPRESSIONS is an input base, a space, and an expression;
;; blank lines and lines starting with # are skipped.  Output lines are
;; tab-separated.
;;
;; MODE "eval": every expression is evaluated in each word size, unsigned
;; and signed, with the variables below.  A line is base, bits, u or s,
;; the expression, then the value in hex and its flags, or "error".
;;
;; MODE "convert": every expression is rewritten from its base into each
;; base, as switching base does.  A line is from, to, the expression, then
;; the rewritten entry, or "nil" when it can't be rewritten.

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

(defun reference-lines (file)
  "Return the (RADIX . EXPRESSION) pairs in FILE."
  (with-temp-buffer
    (insert-file-contents file)
    (delq nil
          (mapcar (lambda (line)
                    (unless (or (string-blank-p line) (string-prefix-p "#" line))
                      (cons (string-to-number (car (split-string line " ")))
                            (substring line (1+ (string-search " " line))))))
                  (split-string (buffer-string) "\n")))))

(let ((mode (nth 2 command-line-args-left)))
  (pcase-dolist (`(,radix . ,expression) (reference-lines (nth 1 command-line-args-left)))
    (pcase mode
      ("eval"
       (dolist (bits '(8 16 32 64))
         (dolist (signed '(nil t))
           (princ (format "%d\t%d\t%s\t%s\t%s\n" radix bits (if signed "s" "u") expression
                          (reference-result expression radix bits signed))))))
      ("convert"
       (dolist (to '(16 10 8 2))
         (princ (format "%d\t%d\t%s\t%s\n" radix to expression
                        (or (progcalc--convert-entry expression radix to) "nil")))))
      (_ (error "Unknown mode %S" mode)))))
