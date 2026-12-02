; RUN: opt -load-pass-plugin=%plugin -passes=dsp-idioms -S "%s" | FileCheck "%s"

declare i32 @llvm.umin.i32(i32, i32)

define i8 @add_u8(i8 %a, i8 %b) {
; CHECK-LABEL: define i8 @add_u8(
; CHECK-NEXT:    [[SAT:%.*]] = call i8 @llvm.uadd.sat.i8(i8 %a, i8 %b)
; CHECK-NEXT:    ret i8 [[SAT]]
  %x = zext i8 %a to i32
  %y = zext i8 %b to i32
  %sum = add nuw nsw i32 %x, %y
  %clip = call i32 @llvm.umin.i32(i32 %sum, i32 255)
  %byte = trunc nuw i32 %clip to i8
  ret i8 %byte
}

define i16 @add_u16(i16 %a, i16 %b) {
; CHECK-LABEL: define i16 @add_u16(
; CHECK-NEXT:    [[SAT:%.*]] = call i16 @llvm.uadd.sat.i16(i16 %a, i16 %b)
; CHECK-NEXT:    ret i16 [[SAT]]
  %x = zext i16 %a to i32
  %y = zext i16 %b to i32
  %sum = add nuw nsw i32 %x, %y
  %clip = call i32 @llvm.umin.i32(i32 %sum, i32 65535)
  %word = trunc nuw i32 %clip to i16
  ret i16 %word
}
