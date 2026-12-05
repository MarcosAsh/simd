.text
.global neon_extra
.type neon_extra, %function
neon_extra:
    ld1     {v0.8h, v1.8h}, [x0]
    ssubl   v2.4s, v0.4h, v1.4h
    mov     v3.16b, v0.16b
    addv    h3, v1.8h
    mov     v4.16b, v0.16b
    urshr   v4.4h, v1.4h, #1
    st1     {v2.8h}, [x0], x1
    st1     {v3.8h}, [x0], x1
    st1     {v4.8h}, [x0], x1
    ld1     {v0.8h, v1.8h}, [x0]
    srshr   v0.8h, v0.8h, #6
    stp     q1, q0, [x0, #32]
    movi    v2.8h, #0x51, lsl #8
    movi    v3.4s, #0x79, lsl #24
    stp     q2, q3, [x0, #64]
    ret
.size neon_extra, .-neon_extra
.section .note.GNU-stack,"",%progbits
