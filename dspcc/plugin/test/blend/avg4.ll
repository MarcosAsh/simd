; RUN: opt -mtriple=x86_64-linux-gnu -load-pass-plugin=%plugin -dsp-early-x86-averages -passes=dsp-idioms -S %s | FileCheck %s
; RUN: opt -mtriple=x86_64-linux-gnu -load-pass-plugin=%plugin -passes=dsp-idioms,dsp-late -S %s | FileCheck %s --check-prefix=SCALAR
; RUN: opt -mtriple=aarch64-linux-gnu -load-pass-plugin=%plugin -passes=dsp-idioms -S %s | FileCheck %s --check-prefix=ARM --implicit-check-not="sub i8"

define i8 @avg4(i8 %a, i8 %b, i8 %c, i8 %d) {
; SCALAR-LABEL: @avg4(
; SCALAR: %rounded = lshr i16 %sum, 2
; CHECK-LABEL: @avg4(
; CHECK:       xor i8
; CHECK:       or i8
; CHECK:       and i8 {{.*}}, 1
; CHECK:       [[AVG:%.*]] = sub i8
; CHECK-NEXT:  ret i8 [[AVG]]
; ARM-LABEL: @avg4(
; ARM:       %rounded = lshr i16 %sum, 2
  %aw = zext i8 %a to i16
  %bw = zext i8 %b to i16
  %cw = zext i8 %c to i16
  %dw = zext i8 %d to i16
  %bias = add i16 %aw, 2
  %ab = add i16 %bias, %bw
  %abc = add i16 %ab, %cw
  %sum = add i16 %abc, %dw
  %rounded = lshr i16 %sum, 2
  %out = trunc i16 %rounded to i8
  ret i8 %out
}

define i8 @wrapping_sum(i8 %a, i8 %b, i8 %c, i8 %d) {
; CHECK-LABEL: @wrapping_sum(
; CHECK:       %rounded = lshr i9 %sum, 2
; CHECK-NEXT:  %out = trunc i9 %rounded to i8
; CHECK-NEXT:  ret i8 %out
  %aw = zext i8 %a to i9
  %bw = zext i8 %b to i9
  %cw = zext i8 %c to i9
  %dw = zext i8 %d to i9
  %bias = add i9 %aw, 2
  %ab = add i9 %bias, %bw
  %abc = add i9 %ab, %cw
  %sum = add i9 %abc, %dw
  %rounded = lshr i9 %sum, 2
  %out = trunc i9 %rounded to i8
  ret i8 %out
}
