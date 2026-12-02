; RUN: opt -load-pass-plugin=%plugin -passes=dsp-idioms -S "%s" | FileCheck "%s" --implicit-check-not=llvm.uadd.sat

declare i32 @llvm.umin.i32(i32, i32)

define i8 @clip_to_254(i8 %a, i8 %b) {
; CHECK-LABEL: define i8 @clip_to_254(
; CHECK:         %clip = call i32 @llvm.umin.i32(i32 %sum, i32 254)
; CHECK:         ret i8 %byte
  %x = zext i8 %a to i32
  %y = zext i8 %b to i32
  %sum = add nuw nsw i32 %x, %y
  %clip = call i32 @llvm.umin.i32(i32 %sum, i32 254)
  %byte = trunc nuw i32 %clip to i8
  ret i8 %byte
}

define i8 @wide_operand(i8 %a, i16 %b) {
; CHECK-LABEL: define i8 @wide_operand(
; CHECK:         %clip = call i32 @llvm.umin.i32(i32 %sum, i32 255)
; CHECK:         ret i8 %byte
  %x = zext i8 %a to i32
  %y = zext i16 %b to i32
  %sum = add nuw nsw i32 %x, %y
  %clip = call i32 @llvm.umin.i32(i32 %sum, i32 255)
  %byte = trunc nuw i32 %clip to i8
  ret i8 %byte
}

define i8 @shared_sum(i8 %a, i8 %b, ptr %raw) {
; CHECK-LABEL: @shared_sum(
; CHECK: store i32 %sum, ptr %raw
; CHECK: ret i8 %byte
  %x = zext i8 %a to i32
  %y = zext i8 %b to i32
  %sum = add i32 %x, %y
  store i32 %sum, ptr %raw
  %clip = call i32 @llvm.umin.i32(i32 %sum, i32 255)
  %byte = trunc i32 %clip to i8
  ret i8 %byte
}
