.text
.global neon_extra
.type neon_extra, %function
neon_extra:
    ld1     {v0.8h, v1.8h}, [x0]
    ldr     q2, [x0, #32]
    trn1    v3.8h, v0.8h, v1.8h
    trn2    v4.4s, v0.4s, v1.4s
    trn1    v5.2d, v0.2d, v2.2d
    trn2    v6.2s, v1.2s, v2.2s
    sshr    v7.8h, v0.8h, #16
    sshr    v16.4h, v1.4h, #3
    srshr   v17.8h, v1.8h, #16
    srshr   v18.8h, v2.8h, #1
    sqshrun v19.4h, v0.4s, #3
    sqshrun2 v19.8h, v1.4s, #1
    sqxtun  v20.8b, v2.8h
    uaddw   v21.8h, v0.8h, v20.8b
    ins     v20.d[1], v1.d[0]
    mvni    v22.8h, #0x5a, lsl #8
    movi    v23.4s, #0x33, lsl #16
    trn2    v29.8h, v0.8h, v2.8h
    trn1    v30.4h, v1.4h, v2.4h
    add     x2, x0, #2
    ld1r    {v24.8h}, [x2]
    ld1     {v25.4h, v26.4h, v27.4h, v28.4h}, [x0]
    mov     x3, x0
    ld1     {v24.s}[3], [x3], x1
    ld1     {v24.s}[1], [x3], x1
    stp     q3, q4, [x0, #64]
    stp     q5, q6, [x0, #96]
    stp     q7, q16, [x0, #128]
    stp     q17, q18, [x0, #160]
    stp     q19, q20, [x0, #192]
    stp     q21, q22, [x0, #224]
    stp     q23, q24, [x0, #256]
    stp     q25, q26, [x0, #288]
    stp     q27, q28, [x0, #320]
    stp     q29, q30, [x0, #352]
    st1     {v24.s}[3], [x3], x1
    ret
.size neon_extra, .-neon_extra
.section .note.GNU-stack,"",%progbits
