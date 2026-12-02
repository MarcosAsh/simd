; RUN: opt -load-pass-plugin=%plugin -passes=dsp-late -mtriple=aarch64 -mattr=+neon -S %s | FileCheck %s --check-prefix=ARM
; RUN: opt -load-pass-plugin=%plugin -passes=dsp-late -mtriple=x86_64 -mattr=+ssse3 -S %s | FileCheck %s --check-prefix=X86

define i1 @mixed_halves() {
; ARM-LABEL: @mixed_halves(
; ARM: [[X:%.*]] = freeze <16 x i16> %x
; ARM-NEXT: [[LO:%.*]] = shufflevector <16 x i16> [[X]],
; ARM-NEXT: call <8 x i8> @llvm.aarch64.neon.sqrshrun.v8i8(<8 x i16> [[LO]],
; ARM-NEXT: [[HI:%.*]] = shufflevector <16 x i16> [[X]],
; ARM-NEXT: call <8 x i8> @llvm.aarch64.neon.sqrshrun.v8i8(<8 x i16> [[HI]],
  %x = select i1 undef, <16 x i16> splat (i16 64), <16 x i16> splat (i16 192)
  %wide = sext <16 x i16> %x to <16 x i32>
  %biased = add <16 x i32> %wide, splat (i32 32)
  %q = ashr <16 x i32> %biased, splat (i32 6)
  %fits = icmp ult <16 x i32> %q, splat (i32 256)
  %nonneg = icmp sgt <16 x i16> %x, splat (i16 -33)
  %limit = sext <16 x i1> %nonneg to <16 x i32>
  %clipped = select <16 x i1> %fits, <16 x i32> %q, <16 x i32> %limit
  %byte = trunc <16 x i32> %clipped to <16 x i8>
  %sum = call i8 @llvm.vector.reduce.add.v16i8(<16 x i8> %byte)
  %test = icmp eq i8 %sum, 32
  ret i1 %test
}

declare i8 @llvm.vector.reduce.add.v16i8(<16 x i8>)

define <16 x i16> @split_product(<16 x i16> %a, <16 x i16> %b) {
; X86-LABEL: @split_product(
; X86-DAG: [[A:%.*]] = freeze <16 x i16> %a
; X86-DAG: [[B:%.*]] = freeze <16 x i16> %b
; X86-DAG: shufflevector <16 x i16> [[A]],
; X86-DAG: shufflevector <16 x i16> [[B]],
; X86: call <8 x i16> @llvm.x86.ssse3.pmul.hr.sw.128
; X86-DAG: shufflevector <16 x i16> [[A]],
; X86-DAG: shufflevector <16 x i16> [[B]],
; X86: call <8 x i16> @llvm.x86.ssse3.pmul.hr.sw.128
  %x = sext <16 x i16> %a to <16 x i32>
  %y = sext <16 x i16> %b to <16 x i32>
  %product = mul <16 x i32> %x, %y
  %biased = add <16 x i32> %product, splat (i32 16384)
  %q = ashr <16 x i32> %biased, splat (i32 15)
  %word = trunc <16 x i32> %q to <16 x i16>
  ret <16 x i16> %word
}
