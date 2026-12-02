; RUN: opt -load-pass-plugin=%plugin -passes=dsp-idioms -verify-each -S %s | FileCheck %s

declare i32 @llvm.smax.i32(i32, i32)
declare i32 @llvm.umin.i32(i32, i32)

define i16 @clip_sub_wide_select(i16 %a, i16 %b) {
; CHECK-LABEL: @clip_sub_wide_select(
; CHECK-NEXT: [[SAT:%.*]] = call i16 @llvm.usub.sat.i16(i16 %a, i16 %b)
; CHECK-NEXT: ret i16 [[SAT]]
  %x = zext i16 %a to i32
  %y = zext i16 %b to i32
  %diff = sub nsw i32 %x, %y
  %fits = icmp ult i32 %diff, 65536
  %positive = icmp sgt i32 %diff, -1
  %mask = sext i1 %positive to i32
  %clip = select i1 %fits, i32 %diff, i32 %mask
  %word = trunc i32 %clip to i16
  ret i16 %word
}

define i8 @clip_bias_narrow_select(i8 %a, i32 %bias, i1 %again) {
; CHECK-LABEL: @clip_bias_narrow_select(
; CHECK:      [[B:%.*]] = freeze i32 %bias
; CHECK-NEXT: [[LOW:%.*]] = call i32 @llvm.smax.i32(i32 [[B]], i32 -255)
; CHECK-NEXT: [[C:%.*]] = call i32 @llvm.smin.i32(i32 [[LOW]], i32 255)
; CHECK-NEXT: [[P:%.*]] = call i32 @llvm.smax.i32(i32 [[C]], i32 0)
; CHECK-NEXT: [[Q:%.*]] = sub i32 [[P]], [[C]]
; CHECK-NEXT: [[UP:%.*]] = trunc i32 [[P]] to i8
; CHECK-NEXT: [[DOWN:%.*]] = trunc i32 [[Q]] to i8
; CHECK:      [[ADD:%.*]] = call i8 @llvm.uadd.sat.i8(i8 %pixel, i8 [[UP]])
; CHECK-NEXT: [[SUB:%.*]] = call i8 @llvm.usub.sat.i8(i8 [[ADD]], i8 [[DOWN]])
; CHECK:      ret i8 [[SUB]]
entry:
  br label %loop
loop:
  %pixel = phi i8 [ %a, %entry ], [ %clip, %loop ]
  %x = zext i8 %pixel to i32
  %sum = add nsw i32 %bias, %x
  %fits = icmp ult i32 %sum, 256
  %positive = icmp sgt i32 %sum, -1
  %mask = sext i1 %positive to i8
  %byte = trunc nuw i32 %sum to i8
  %clip = select i1 %fits, i8 %byte, i8 %mask
  br i1 %again, label %loop, label %exit
exit:
  ret i8 %clip
}

define void @bias_from_load(ptr %pixels, ptr %offset, i32 %count) {
; CHECK-LABEL: @bias_from_load(
; CHECK: %bias = load i32, ptr %offset
; CHECK: [[UP:%.*]] = trunc i32 {{.*}} to i16
; CHECK-NEXT: [[DOWN:%.*]] = trunc i32 {{.*}} to i16
; CHECK-NEXT: br label %loop
; CHECK: loop:
; CHECK: [[ADD:%.*]] = call i16 @llvm.uadd.sat.i16(i16 %pixel, i16 [[UP]])
; CHECK-NEXT: [[SUB:%.*]] = call i16 @llvm.usub.sat.i16(i16 [[ADD]], i16 [[DOWN]])
; CHECK-NEXT: store i16 [[SUB]]
entry:
  %bias = load i32, ptr %offset
  br label %loop
loop:
  %i = phi i32 [ 0, %entry ], [ %next, %loop ]
  %addr = getelementptr i16, ptr %pixels, i32 %i
  %pixel = load i16, ptr %addr
  %x = zext i16 %pixel to i32
  %sum = add nsw i32 %x, %bias
  %low = call i32 @llvm.smax.i32(i32 %sum, i32 0)
  %high = call i32 @llvm.umin.i32(i32 %low, i32 65535)
  %word = trunc i32 %high to i16
  store i16 %word, ptr %addr
  %next = add i32 %i, 1
  %done = icmp eq i32 %next, %count
  br i1 %done, label %exit, label %loop
exit:
  ret void
}

define void @bias_without_preheader(ptr %addr, i32 %bias, i1 %enter, i1 %again) {
; CHECK-LABEL: @bias_without_preheader(
; CHECK: loop:
; CHECK: freeze i32 %bias
; CHECK: call i8 @llvm.uadd.sat.i8
; CHECK: call i8 @llvm.usub.sat.i8
entry:
  br i1 %enter, label %loop, label %exit
loop:
  %pixel = load i8, ptr %addr
  %x = zext i8 %pixel to i32
  %sum = add nsw i32 %x, %bias
  %low = call i32 @llvm.smax.i32(i32 %sum, i32 0)
  %high = call i32 @llvm.umin.i32(i32 %low, i32 255)
  %byte = trunc i32 %high to i8
  store i8 %byte, ptr %addr
  br i1 %again, label %loop, label %exit
exit:
  ret void
}
