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
;; MODE "real": every expression is evaluated in real mode, with integer
;; variables read in a 32- and a 64-bit word, unsigned and signed.  A line
;; is base, bits, u or s, the expression, then the value as the result line
;; prints it, or "error".
;;
;; MODE "convert": every expression is rewritten from its base into each
;; base, as switching base does.  A line is from, to, the expression, then
;; the rewritten entry, or "nil" when it can't be rewritten.

(load (expand-file-name (nth 0 command-line-args-left)) nil t)

;; Where progcalc deliberately differs from progcalc.el (2026-12-13), the elisp is given an
;; equivalent it accepts, so it still supplies the expected value. In DEC, digits with an exponent
;; and no point ("1e3") are a float in progcalc, as in C, where progcalc.el wants the point: in
;; real mode it is given "1.0e3". In integer mode progcalc reads it as the whole number it names,
;; so the elisp is given its digits ("1000"); one that isn't whole ("2e-5") is left as it is, an
;; error in both. With an "f" it is a float in both modes. The output names the expression as
;; written.
(defconst reference-exponent-only
  "\\(\\`\\|[^[:alnum:]_.]\\)\\([0-9]+\\)\\([eE][-+]?[0-9]+\\)\\([fF]?\\)")

(defun reference-whole-number (digits exponent)
  "Return DIGITS times ten to EXPONENT (\"e3\", \"E-5\") as digits, or nil if it isn't whole."
  (let ((power (string-to-number (substring exponent 1))))
    (cond
     ((not (string-match-p "[1-9]" digits)) "0")
     ((>= power 0) (concat digits (make-string power ?0)))
     ;; A negative power is whole only if it takes away nothing but trailing zeros.
     (t (let ((zeros (- (length digits) (string-match-p "0*\\'" digits))))
          (and (>= zeros (- power))
               (substring digits 0 (+ (length digits) power))))))))

(defun reference-for-elisp (expression radix &optional integer)
  "Return EXPRESSION as progcalc.el should read it, in RADIX, in integer mode if INTEGER."
  (if (/= radix 10)
      expression
    (replace-regexp-in-string
     reference-exponent-only
     (lambda (match)
       (let ((before (match-string 1 match))
             (digits (match-string 2 match))
             (exponent (match-string 3 match))
             (single (match-string 4 match)))
         (concat before
                 (or (and integer (string-empty-p single) (reference-whole-number digits exponent))
                     (and integer (string-empty-p single) (concat digits exponent))
                     (concat digits ".0" exponent single)))))
     expression t t)))

(defun reference-from-elisp (text expression radix)
  "Return TEXT, written by progcalc.el from EXPRESSION, with literals as EXPRESSION had them."
  (let ((start 0))
    (while (and (= radix 10) (string-match reference-exponent-only expression start))
      (let ((digits (match-string 2 expression))
            (exponent (match-string 3 expression)))
        (setq text (string-replace (concat digits ".0" exponent) (concat digits exponent) text)
              start (match-end 0))))
    text))

(defconst reference-variables '(("mask" . #xFF00) ("x" . 5) ("r" . 2.5) ("neg" . -2.5) ("big" . 1e30)))
(defconst reference-ans 42)
(defconst reference-pin #x1234)

;; Any error counts, not only progcalc-error: the calculator shows every error's message.
(defun reference-result (expression radix bits signed)
  (condition-case nil
      (let* ((parsed (progcalc--parse expression radix))
             (result (progcalc--eval (cdr parsed) bits signed reference-variables
                                     reference-ans reference-pin))
             (flags (sort (mapcar #'symbol-name (cdr result)) #'string<)))
        (format "%X\t%s" (car result) (if flags (string-join flags ",") "-")))
    (error "error")))

(defun reference-real-result (expression radix bits signed)
  (condition-case nil
      (let* ((parsed (progcalc--parse expression radix))
             (result (progcalc--eval (cdr parsed) bits signed reference-variables
                                     reference-ans reference-pin t)))
        (progcalc--format-float (car result) 64))
    (error "error")))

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
                          (reference-result (reference-for-elisp expression radix t) radix bits signed))))))
      ("real"
       (dolist (bits '(32 64))
         (dolist (signed '(nil t))
           (princ (format "%d\t%d\t%s\t%s\t%s\n" radix bits (if signed "s" "u") expression
                          (reference-real-result (reference-for-elisp expression radix) radix bits signed))))))
      ("convert"
       (dolist (to '(16 10 8 2))
         (princ (format "%d\t%d\t%s\t%s\n" radix to expression
                        (let ((converted (progcalc--convert-entry (reference-for-elisp expression radix) radix to)))
                          (if converted (reference-from-elisp converted expression radix) "nil"))))))
      (_ (error "Unknown mode %S" mode)))))
