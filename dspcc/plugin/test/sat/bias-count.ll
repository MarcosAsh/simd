; RUN: opt -load-pass-plugin=%plugin -passes=loop-unroll,dsp-idioms -S %s | FileCheck %s

target triple = "x86_64-linux-gnu"
declare i32 @llvm.smax.i32(i32, i32)
declare i32 @llvm.umin.i32(i32, i32)
declare void @sink(...)

define i8 @constant(i8 %a) {
; CHECK-LABEL: @constant(
; CHECK: call i8 @llvm.uadd.sat.i8(i8 %a,
; CHECK: call i8 @llvm.usub.sat.i8(
  %x = zext i8 %a to i32
  %sum = add nsw i32 %x, -7
  %low = call i32 @llvm.smax.i32(i32 %sum, i32 0)
  %high = call i32 @llvm.umin.i32(i32 %low, i32 255)
  %byte = trunc i32 %high to i8
  ret i8 %byte
}

define i8 @other_uses(i8 %a, i32 %bias) {
; CHECK-LABEL: @other_uses(
; CHECK-NOT: .sat.
; CHECK: ret i8 %byte
  call void (...) @sink(i32 %bias, i32 %bias, i32 %bias, i32 %bias, i32 %bias, i32 %bias, i32 %bias, i32 %bias, i32 %bias, i32 %bias, i32 %bias, i32 %bias, i32 %bias, i32 %bias, i32 %bias)
  %x = zext i8 %a to i32
  %sum = add nsw i32 %x, %bias
  %low = call i32 @llvm.smax.i32(i32 %sum, i32 0)
  %high = call i32 @llvm.umin.i32(i32 %low, i32 255)
  %byte = trunc i32 %high to i8
  ret i8 %byte
}

define void @byte_bias_first(ptr %dst, i8 %b) {
; CHECK-LABEL: @byte_bias_first(
; CHECK-COUNT-16: call i8 @llvm.uadd.sat.i8
entry:
  %bias = zext i8 %b to i32
  br label %loop
loop:
  %i = phi i64 [ 0, %entry ], [ %next, %loop ]
  %p = getelementptr i8, ptr %dst, i64 %i
  %pixel = load i8, ptr %p
  %ext = zext i8 %pixel to i32
  %wide = add nsw i32 %bias, %ext
  %lo = call i32 @llvm.smax.i32(i32 %wide, i32 0)
  %hi = call i32 @llvm.umin.i32(i32 %lo, i32 255)
  %res = trunc i32 %hi to i8
  store i8 %res, ptr %p
  %next = add nuw i64 %i, 1
  %done = icmp eq i64 %next, 16
  br i1 %done, label %exit, label %loop, !llvm.loop !0
exit:
  ret void
}
!0 = distinct !{!0, !1}
!1 = !{!"llvm.loop.unroll.full"}
