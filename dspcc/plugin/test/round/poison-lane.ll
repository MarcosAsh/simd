; RUN: opt -load-pass-plugin=%plugin -passes=dsp-late -mtriple=aarch64 -S %s | FileCheck %s

define i8 @first() "target-features"="+neon" {
; CHECK-LABEL: @first(
; CHECK: [[N:%.*]] = call <8 x i8> @llvm.aarch64.neon.sqrshrun.v8i8
; CHECK-NEXT: [[F:%.*]] = freeze <8 x i8> [[N]]
; CHECK-NEXT: bitcast <8 x i8> [[F]] to <2 x i32>
  %x = insertelement <4 x i16> <i16 64, i16 0, i16 0, i16 0>, i16 poison, i32 1
  %wide = sext <4 x i16> %x to <4 x i32>
  %biased = add <4 x i32> %wide, splat (i32 32)
  %q = ashr <4 x i32> %biased, splat (i32 6)
  %fits = icmp ult <4 x i32> %q, splat (i32 256)
  %nonneg = icmp sgt <4 x i16> %x, splat (i16 -33)
  %limit = sext <4 x i1> %nonneg to <4 x i32>
  %clipped = select <4 x i1> %fits, <4 x i32> %q, <4 x i32> %limit
  %byte = trunc <4 x i32> %clipped to <4 x i8>
  %first = extractelement <4 x i8> %byte, i32 0
  ret i8 %first
}
