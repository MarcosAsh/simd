.text
.global ref, bad, bad_stride, ref_alias
.type ref, %function
.type bad, %function
.type bad_stride, %function
ref:
ref_alias:
    ldrh w2, [x0]
    add w2, w2, #1
    add x3, x0, x1
    strh w2, [x3]
    ret
.size ref, .-ref
bad:
    ldrh w2, [x0]
    add w2, w2, #1
    add x3, x0, x1
    strh w2, [x3]
    mov x19, xzr
    mov v8.16b, v0.16b
    sub sp, sp, #64
    ret
.size bad, .-bad
bad_stride:
    ldrh w2, [x0]
    add w2, w2, #1
    add x3, x0, w1, uxtw
    strh w2, [x3]
    ret
.size bad_stride, .-bad_stride
.section .note.GNU-stack,"",%progbits
.text
.global saves, clobber_fp, clobber_d15
.type saves, %function
.type clobber_fp, %function
.type clobber_d15, %function
saves:
    stp x19, x20, [sp, #-16]!
    sub sp, sp, #32
    stp q8, q9, [sp]
    mov x19, xzr
    mov v8.16b, v0.16b
    ldr q8, [sp]
    ldr q9, [sp, #16]
    add sp, sp, #32
    ldp x19, x20, [sp], #16
    ldrh w2, [x0]
    mov v15.h[4], w2
    add w2, w2, #1
    add x3, x0, x1
    strh w2, [x3]
    ret
.size saves, .-saves
clobber_fp:
    ldrh w2, [x0]
    add w2, w2, #1
    add x3, x0, x1
    strh w2, [x3]
    mov x29, xzr
    ret
.size clobber_fp, .-clobber_fp
clobber_d15:
    ldrh w2, [x0]
    add w2, w2, #1
    add x3, x0, x1
    strh w2, [x3]
    mov v15.16b, v0.16b
    ret
.size clobber_d15, .-clobber_d15
