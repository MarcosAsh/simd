; RUN: opt -mtriple=aarch64-linux-gnu -load-pass-plugin=%plugin -passes=dsp-idioms -S %s | FileCheck %s --check-prefixes=CHECK,ARM
; RUN: opt -mtriple=x86_64-linux-gnu -load-pass-plugin=%plugin -passes=dsp-idioms -S %s | FileCheck %s --check-prefixes=CHECK,X86

define i8 @exact(i8 %a, i8 %b, i8 %alpha) {
; CHECK-LABEL: @exact(
; CHECK: [[W:%.*]] = freeze i8 %alpha
; CHECK: xor i8 [[W]], -1
; CHECK: mul i16
; CHECK: add nuw i16
; ARM: [[TOTAL:%.*]] = freeze i16
; ARM: [[BIASED:%.*]] = add nuw i16 [[TOTAL]], 128
; ARM: [[HI:%.*]] = lshr i16 [[BIASED]], 8
; ARM: [[SUM:%.*]] = add nuw i16 [[BIASED]], [[HI]]
; ARM: lshr i16 [[SUM]], 8
; X86: [[SCALED:%.*]] = mul nuw i32 {{.*}}, 257
; X86: lshr i32 [[SCALED]], 16
; CHECK: trunc nuw
  %x = zext i8 %a to i32
  %y = zext i8 %b to i32
  %w = zext i8 %alpha to i32
  %inv = xor i32 %w, 255
  %p = mul i32 %w, %x
  %q = mul i32 %y, %inv
  %weighted = add i32 %q, %p
  %sum = add i32 127, %weighted
  %value = udiv i32 %sum, 255
  %out = trunc i32 %value to i8
  ret i8 %out
}

define i8 @shift255(i8 %a, i8 %b, i8 %alpha) {
; CHECK-LABEL: @shift255(
; CHECK: xor i8 {{.*}}, -1
; CHECK: mul i16
; CHECK: add nuw i16 {{.*}}, 127
; CHECK: lshr i16 {{.*}}, 8
  %x = zext i8 %a to i32
  %y = zext i8 %b to i32
  %w = zext i8 %alpha to i32
  %inv = xor i32 %w, 255
  %p = mul i32 %w, %x
  %q = mul i32 %y, %inv
  %biased = add i32 %p, 127
  %sum = add i32 %biased, %q
  %value = lshr i32 %sum, 8
  %out = trunc i32 %value to i8
  ret i8 %out
}

define i8 @shift256(i8 %a, i8 %b, i8 %alpha) {
; CHECK-LABEL: @shift256(
; CHECK: [[B:%.*]] = freeze i8 %b
; CHECK: sub i16
; CHECK: mul i16
; CHECK: add i16 {{.*}}, 128
; CHECK: lshr i16 {{.*}}, 8
; CHECK: add i8 [[B]],
  %x = zext i8 %a to i32
  %y = zext i8 %b to i32
  %w = zext i8 %alpha to i32
  %inv = sub i32 256, %w
  %p = mul i32 %w, %x
  %q = mul i32 %y, %inv
  %biased = add i32 %p, 128
  %sum = add i32 %biased, %q
  %value = lshr i32 %sum, 8
  %out = trunc i32 %value to i8
  ret i8 %out
}

define i8 @separate_weights(i8 %a, i8 %b, i8 %alpha, i8 %other) {
; CHECK-LABEL: @separate_weights(
; CHECK: %value = udiv i32 %sum, 255
; CHECK: ret i8 %out
  %x = zext i8 %a to i32
  %y = zext i8 %b to i32
  %w = zext i8 %alpha to i32
  %w2 = zext i8 %other to i32
  %inv = xor i32 %w2, 255
  %p = mul i32 %w, %x
  %q = mul i32 %y, %inv
  %biased = add i32 %p, 127
  %sum = add i32 %biased, %q
  %value = udiv i32 %sum, 255
  %out = trunc i32 %value to i8
  ret i8 %out
}

define i8 @wide_pixel(i8 %a, i16 %b, i8 %alpha) {
; CHECK-LABEL: @wide_pixel(
; CHECK: %value = udiv i32 %sum, 255
; CHECK: ret i8 %out
  %x = zext i8 %a to i32
  %y = zext i16 %b to i32
  %w = zext i8 %alpha to i32
  %inv = xor i32 %w, 255
  %p = mul i32 %w, %x
  %q = mul i32 %y, %inv
  %biased = add i32 %p, 127
  %sum = add i32 %biased, %q
  %value = udiv i32 %sum, 255
  %out = trunc i32 %value to i8
  ret i8 %out
}

define i8 @different_bias(i8 %a, i8 %b, i8 %alpha) {
; CHECK-LABEL: @different_bias(
; CHECK: %value = udiv i32 %sum, 255
; CHECK: ret i8 %out
  %x = zext i8 %a to i32
  %y = zext i8 %b to i32
  %w = zext i8 %alpha to i32
  %inv = xor i32 %w, 255
  %p = mul i32 %w, %x
  %q = mul i32 %y, %inv
  %biased = add i32 %p, 128
  %sum = add i32 %biased, %q
  %value = udiv i32 %sum, 255
  %out = trunc i32 %value to i8
  ret i8 %out
}
