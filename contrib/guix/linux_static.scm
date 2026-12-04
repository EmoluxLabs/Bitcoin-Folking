(use-modules (toolchains))

(packages->manifest
 (append
  (let ((target (getenv "HOST")))
    (cond ((string-contains target "-linux-")
           (list (make-obscoin-cross-toolchain target
                                               #:base-gcc linux-base-gcc-minimal)))
          (else '())))))
