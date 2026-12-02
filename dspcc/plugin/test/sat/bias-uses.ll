; RUN: opt -load-pass-plugin=%plugin -passes=loop-unroll,dsp-idioms -S %s | FileCheck %s --check-prefix=FULL
; RUN: sed 's/%next, 16/%next, 15/' %s | opt -load-pass-plugin=%plugin -passes=loop-unroll,dsp-idioms -S | FileCheck %s --check-prefix=SHORT --implicit-check-not=.sat.
; RUN: opt -mtriple=aarch64-linux-gnu -mattr=-neon -load-pass-plugin=%plugin -passes=loop-unroll,dsp-idioms -S %s | FileCheck %s --check-prefix=NOVEC --implicit-check-not=.sat.
; FULL-LABEL: @pixels(
; FULL-COUNT-16: call i8 @llvm.uadd.sat.i8
; SHORT-LABEL: @pixels(
; SHORT-COUNT-15: add nsw i32
; NOVEC-LABEL: @pixels(
; NOVEC-COUNT-16: add nsw i32

target triple = "x86_64-linux-gnu"
declare i32 @llvm.smax.i32(i32, i32)
declare i32 @llvm.umin.i32(i32, i32)
define void @pixels(ptr %dst, i32 %bias) {
entry:
  br label %loop
loop:
  %i = phi i64 [ 0, %entry ], [ %next, %loop ]
  %p = getelementptr i8, ptr %dst, i64 %i
  %pixel = load i8, ptr %p
  %ext = zext i8 %pixel to i32
  %wide = add nsw i32 %ext, %bias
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
