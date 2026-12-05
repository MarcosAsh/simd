.text
.global qpel_lanes
.type qpel_lanes, %function
qpel_lanes:
    ld1     {v0.8h, v1.8h}, [x0], #32
    ld1     {v2.8h, v3.8h}, [x0]
    sub     x0, x0, #32
    mov     v4.16b, v0.16b
    mla     v4.8h, v1.8h, v2.h[1]
    mov     v5.16b, v0.16b
    mls     v5.8h, v1.8h, v3.h[6]
    uaddl   v6.8h, v0.8b, v1.8b
    sqrshrun v7.8b, v0.8h, #5
    sqrshrun v16.8b, v1.8h, #1
    urhadd  v17.8b, v0.8b, v1.8b
    urhadd  v18.16b, v2.16b, v3.16b
    saddl   v19.4s, v0.4h, v1.4h
    saddl2  v20.4s, v0.8h, v1.8h
    mov     v21.16b, v0.16b
    rshrn   v21.4h, v2.4s, #10
    rshrn2  v21.8h, v3.4s, #10
    ext     v22.8b, v0.8b, v1.8b, #3
    ext     v23.8b, v2.8b, v3.8b, #5
    ldr     w3, [x0, #4]
    mov     v24.16b, v1.16b
    mov     v24.s[2], w3
    mov     v25.16b, v3.16b
    rshrn2  v25.8h, v0.4s, #16
    stp     q4, q5, [x0, #64]
    stp     q6, q7, [x0, #96]
    stp     q16, q17, [x0, #128]
    stp     q18, q19, [x0, #160]
    stp     q20, q21, [x0, #192]
    stp     q22, q23, [x0, #224]
    stp     q24, q25, [x0, #256]
    ret
.size qpel_lanes, .-qpel_lanes
.section .note.GNU-stack,"",%progbits
