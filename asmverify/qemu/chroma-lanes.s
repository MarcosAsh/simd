.text
.global chroma_extra
.type chroma_extra, %function
chroma_extra:
    mov     x9, x0
    prfm    pldl1strm, [x0]
    prfm    pldl1strm, [x0, x1]
    ld1     {v4.8b, v5.8b}, [x0], x1
    ld1     {v6.8b, v7.8b}, [x0], #16
    ldrb    w2, [x9, #32]
    ldrb    w3, [x9, #33]
    ldrb    w4, [x9, #34]
    ldrb    w5, [x9, #35]
    tst     w4, w5
    csinc   w6, w2, w3, ne
    ands    x7, x4, x5, lsl #1
    csinc   x8, x2, x3, eq
    strb    w6, [x9, #36]
    strb    w7, [x9, #37]
    strb    w8, [x9, #38]
    sub     w12, w4, #128
    ands    w13, w12, w5
    csinc   w14, w2, w3, mi
    strb    w14, [x9, #39]
    mov     w11, #0
    cbz     w4, 1f
    add     w11, w11, #1
1:  cbnz    w5, 2f
    add     w11, w11, #2
2:  cbz     x4, 3f
    add     w11, w11, #4
3:  cbnz    x5, 4f
    add     w11, w11, #8
4:  strb    w11, [x9, #40]
    dup     v0.8b, w2
    dup     v1.8b, w3
    umull   v16.8h, v4.8b, v0.8b
    umlal   v16.8h, v5.8b, v1.8b
    umlal   v16.8h, v6.8b, v7.8b
    mov     v17.16b, v16.16b
    rshrn   v17.8b, v16.8h, #6
    ext     v18.8b, v4.8b, v5.8b, #3
    ext     v19.8b, v6.8b, v7.8b, #7
    rshrn   v20.8b, v16.8h, #1
    rshrn   v21.8b, v16.8h, #8
    urhadd  v22.8b, v6.8b, v7.8b
    rev64   v23.2s, v4.2s
    mov     v24.16b, v16.16b
    rev64   v24.4s, v16.4s
    mov     v25.16b, v16.16b
    ld1     {v25.s}[1], [x9]
    add     x10, x9, #2
    ld1     {v25.h}[6], [x10]
    add     x15, x9, #42
    st1     {v20.h}[3], [x15], #2
    st1     {v21.h}[1], [x15], x1
    add     x10, x9, #48
    st1     {v17.8h}, [x10], x1
    st1     {v18.8b}, [x10], #8
    st1     {v19.8b}, [x10], #8
    st1     {v20.8b}, [x10], #8
    st1     {v21.8b}, [x10], #8
    st1     {v22.8b}, [x10], #8
    st1     {v23.8b}, [x10], #8
    st1     {v24.8h}, [x10], x1
    st1     {v25.8h}, [x10], x1
    ret
.size chroma_extra, .-chroma_extra
.section .note.GNU-stack,"",%progbits
