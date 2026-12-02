; RUN: opt -mtriple=aarch64-linux-gnu -load-pass-plugin=%plugin -passes=dsp-idioms -S %s | FileCheck %s --check-prefixes=CHECK,ARM
; RUN: opt -mtriple=x86_64-linux-gnu -load-pass-plugin=%plugin -dsp-early-x86-averages -passes=dsp-idioms -S %s | FileCheck %s --check-prefixes=CHECK,X86
; RUN: opt -mtriple=x86_64-linux-gnu -load-pass-plugin=%plugin -passes=dsp-idioms,dsp-late -S %s | FileCheck %s --check-prefix=SCALAR

define i8 @filter(i8 %a, i8 %b, i8 %c) {
; SCALAR-LABEL: @filter(
; SCALAR: %q = lshr i16 %abc, 2
; CHECK-LABEL: define i8 @filter(
; X86-DAG: [[NA:%.*]] = xor i8 %a, -1
; X86-DAG: [[NC:%.*]] = xor i8 %c, -1
; X86-DAG: [[X:%.*]] = zext i8 [[NA]] to i16
; X86-DAG: [[Z:%.*]] = zext i8 [[NC]] to i16
; ARM-DAG: [[X:%.*]] = zext i8 %a to i16
; ARM-DAG: [[Z:%.*]] = zext i8 %c to i16
; CHECK: [[PAIR:%.*]] = add i16 [[X]], [[Z]]
; X86: [[BIASED:%.*]] = add i16 [[PAIR]], 1
; X86: [[HALF:%.*]] = lshr i16 [[BIASED]], 1
; ARM: [[HALF:%.*]] = lshr i16 [[PAIR]], 1
; CHECK: [[BYTE:%.*]] = trunc i16 [[HALF]] to i8
; X86: [[FLOOR:%.*]] = xor i8 [[BYTE]], -1
; X86: [[OUTER:%.*]] = zext i8 [[FLOOR]] to i16
; ARM: [[OUTER:%.*]] = zext i8 [[BYTE]] to i16
; CHECK: [[CENTER:%.*]] = zext i8 %b to i16
; CHECK: [[SUM:%.*]] = add i16 [[OUTER]], [[CENTER]]
; CHECK: [[ROUNDED:%.*]] = add i16 [[SUM]], 1
; CHECK: [[AVG:%.*]] = lshr i16 [[ROUNDED]], 1
; CHECK: [[OUT:%.*]] = trunc i16 [[AVG]] to i8
; CHECK: ret i8 [[OUT]]
  %x = zext i8 %a to i16
  %y = zext i8 %b to i16
  %z = zext i8 %c to i16
  %yc = shl i16 %y, 1
  %bias = add i16 %x, 2
  %ab = add i16 %bias, %yc
  %abc = add i16 %ab, %z
  %q = lshr i16 %abc, 2
  %out = trunc i16 %q to i8
  ret i8 %out
}

define i8 @sum_wraps(i8 %a, i8 %b, i8 %c) {
; CHECK-LABEL: define i8 @sum_wraps(
; CHECK: %q = lshr i9 %abc, 2
; CHECK-NEXT: %out = trunc i9 %q to i8
; CHECK-NEXT: ret i8 %out
  %x = zext i8 %a to i9
  %y = zext i8 %b to i9
  %z = zext i8 %c to i9
  %yc = shl i9 %y, 1
  %bias = add i9 %x, 2
  %ab = add i9 %bias, %yc
  %abc = add i9 %ab, %z
  %q = lshr i9 %abc, 2
  %out = trunc i9 %q to i8
  ret i8 %out
}

define i8 @wide_center(i8 %a, i9 %b, i8 %c) {
; CHECK-LABEL: define i8 @wide_center(
; CHECK: %q = lshr i16 %abc, 2
; CHECK-NEXT: %out = trunc i16 %q to i8
; CHECK-NEXT: ret i8 %out
  %x = zext i8 %a to i16
  %y = zext i9 %b to i16
  %z = zext i8 %c to i16
  %yc = shl i16 %y, 1
  %bias = add i16 %x, 2
  %ab = add i16 %bias, %yc
  %abc = add i16 %ab, %z
  %q = lshr i16 %abc, 2
  %out = trunc i16 %q to i8
  ret i8 %out
}
