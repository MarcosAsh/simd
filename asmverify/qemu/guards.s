.text
.macro kernel name
.global \name
.type \name,%function
\name:
.endm

kernel identity
    ret

kernel symbolic_branch
    ldrh w2, [x0]
    cmp w2, #1
    b.eq 1f
    strh wzr, [x0]
1:  ret

kernel symbolic_address
    ldrh w2, [x0]
    ldrh w3, [x0, x2]
    ret

kernel cross_end
    add x2, x0, #1
    ldrh w3, [x2]
    ret

kernel readonly_store
    adrp x2, readonly
    add x2, x2, :lo12:readonly
    strh wzr, [x2]
    ret

kernel stack_read
    sub sp, sp, #16
    ldrh w2, [sp]
    add sp, sp, #16
    ret

kernel scalar_sp
    sub sp, sp, #8
    ldrh w2, [sp]
    add sp, sp, #8
    ret

kernel neon_sp
    sub sp, sp, #8
    ld1 {v0.8h}, [sp]
    add sp, sp, #8
    ret

kernel unknown_op
    udiv x3, x1, x1
    ret

kernel unknown_output
    strh w3, [x0]
    ret

kernel stack_roundtrip
    ldrh w2, [x0]
    stp x2, x30, [sp, #-16]!
    mov w2, wzr
    ldp x2, x30, [sp], #16
    strh w2, [x0]
    ret

kernel change_two
    mov w2, #42
    strh w2, [x0]
    mov w2, #17
    strh w2, [x0, #2]
    ret

kernel block_end
    add x1, x1, #7
    ldrh w3, [x1]
    ret

kernel clip_regions
    ldrb w3, [x0]
    cmp w3, #3
    csel w3, w3, wzr, ls
    strb w3, [x0]
    ldrsh w3, [x1]
    mov w4, #-17
    cmp w3, w4
    csel w3, w3, wzr, ge
    mov w4, #-14
    cmp w3, w4
    csel w3, w3, wzr, le
    strh w3, [x1]
    ret

.section .rodata
readonly: .hword 1234
