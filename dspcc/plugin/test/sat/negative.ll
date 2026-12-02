; RUN: opt -load-pass-plugin=%plugin -passes=dsp-idioms -S %s | FileCheck %s --implicit-check-not=.sat.

declare i32 @llvm.smax.i32(i32, i32)
declare i32 @llvm.umin.i32(i32, i32)

define i8 @single_pixel_bias(i8 %a, i32 %bias) {
; CHECK-LABEL: @single_pixel_bias(
; CHECK: ret i8 %byte
  %x = zext i8 %a to i32
  %sum = add nsw i32 %x, %bias
  %low = call i32 @llvm.smax.i32(i32 %sum, i32 0)
  %high = call i32 @llvm.umin.i32(i32 %low, i32 255)
  %byte = trunc i32 %high to i8
  ret i8 %byte
}

define i8 @signed_difference(i8 %a, i8 %b) {
; CHECK-LABEL: @signed_difference(
; CHECK: ret i8 %byte
  %x = sext i8 %a to i32
  %y = sext i8 %b to i32
  %diff = sub nsw i32 %x, %y
  %clip = call i32 @llvm.smax.i32(i32 %diff, i32 0)
  %byte = trunc i32 %clip to i8
  ret i8 %byte
}

define i8 @wider_subtrahend(i8 %a, i16 %b) {
; CHECK-LABEL: @wider_subtrahend(
; CHECK: ret i8 %byte
  %x = zext i8 %a to i32
  %y = zext i16 %b to i32
  %diff = sub nsw i32 %x, %y
  %clip = call i32 @llvm.smax.i32(i32 %diff, i32 0)
  %byte = trunc i32 %clip to i8
  ret i8 %byte
}

define i8 @wrapping_bias(i8 %a, i32 %bias) {
; CHECK-LABEL: @wrapping_bias(
; CHECK: ret i8 %byte
  %x = zext i8 %a to i32
  %sum = add i32 %x, -7
  %low = call i32 @llvm.smax.i32(i32 %sum, i32 0)
  %high = call i32 @llvm.umin.i32(i32 %low, i32 255)
  %byte = trunc i32 %high to i8
  ret i8 %byte
}

define i8 @lower_clamp_only(i8 %a, i32 %bias) {
; CHECK-LABEL: @lower_clamp_only(
; CHECK: ret i8 %byte
  %x = zext i8 %a to i32
  %sum = add nsw i32 %x, -7
  %low = call i32 @llvm.smax.i32(i32 %sum, i32 0)
  %byte = trunc i32 %low to i8
  ret i8 %byte
}

define i8 @clip_to_254(i8 %a, i32 %bias) {
; CHECK-LABEL: @clip_to_254(
; CHECK: ret i8 %byte
  %x = zext i8 %a to i32
  %sum = add nsw i32 %x, -7
  %low = call i32 @llvm.smax.i32(i32 %sum, i32 0)
  %high = call i32 @llvm.umin.i32(i32 %low, i32 254)
  %byte = trunc i32 %high to i8
  ret i8 %byte
}

define i8 @unrelated_sign(i8 %a, i32 %bias, i32 %other) {
; CHECK-LABEL: @unrelated_sign(
; CHECK: ret i8 %clip
  %x = zext i8 %a to i32
  %sum = add nsw i32 %x, -7
  %fits = icmp ult i32 %sum, 256
  %positive = icmp sgt i32 %other, -1
  %mask = sext i1 %positive to i8
  %byte = trunc i32 %sum to i8
  %clip = select i1 %fits, i8 %byte, i8 %mask
  ret i8 %clip
}

define void @varying_bias(ptr %pixels, ptr %biases, i32 %count) {
; CHECK-LABEL: @varying_bias(
; CHECK: store i8 %byte
entry:
  br label %loop
loop:
  %i = phi i32 [ 0, %entry ], [ %next, %loop ]
  %addr = getelementptr i8, ptr %pixels, i32 %i
  %offset = getelementptr i32, ptr %biases, i32 %i
  %pixel = load i8, ptr %addr
  %bias = load i32, ptr %offset
  %x = zext i8 %pixel to i32
  %sum = add nsw i32 %x, %bias
  %low = call i32 @llvm.smax.i32(i32 %sum, i32 0)
  %high = call i32 @llvm.umin.i32(i32 %low, i32 255)
  %byte = trunc i32 %high to i8
  store i8 %byte, ptr %addr
  %next = add i32 %i, 1
  %done = icmp eq i32 %next, %count
  br i1 %done, label %exit, label %loop
exit:
  ret void
}

define i8 @sub_shared(i8 %a, i8 %b, ptr %raw) {
; CHECK-LABEL: @sub_shared(
; CHECK: store i32 %diff, ptr %raw
; CHECK: ret i8 %byte
  %x = zext i8 %a to i32
  %y = zext i8 %b to i32
  %diff = sub i32 %x, %y
  store i32 %diff, ptr %raw
  %clip = call i32 @llvm.smax.i32(i32 %diff, i32 0)
  %byte = trunc i32 %clip to i8
  ret i8 %byte
}
