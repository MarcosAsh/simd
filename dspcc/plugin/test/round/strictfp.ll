; RUN: opt -load-pass-plugin=%plugin -passes=dsp-late -S %s | FileCheck %s --implicit-check-not=llvm.aarch64.neon.sq

target triple = "aarch64-unknown-linux-gnu"

define i64 @observe(ptr %input, ptr %output) strictfp "target-features"="+neon" {
; CHECK-LABEL: @observe(
; CHECK: call void @llvm.set.fpenv.i64
; CHECK: store volatile <8 x i8> %byte
; CHECK: call i64 @llvm.get.fpenv.i64
  call void @llvm.set.fpenv.i64(i64 0)
  %x = load volatile <8 x i16>, ptr %input, align 2
  %wide = sext <8 x i16> %x to <8 x i32>
  %biased = add <8 x i32> %wide, splat (i32 32)
  %q = ashr <8 x i32> %biased, splat (i32 6)
  %fits = icmp ult <8 x i32> %q, splat (i32 256)
  %nonneg = icmp sgt <8 x i16> %x, splat (i16 -33)
  %limit = sext <8 x i1> %nonneg to <8 x i32>
  %clipped = select <8 x i1> %fits, <8 x i32> %q, <8 x i32> %limit
  %byte = trunc <8 x i32> %clipped to <8 x i8>
  store volatile <8 x i8> %byte, ptr %output, align 1
  %state = call i64 @llvm.get.fpenv.i64()
  ret i64 %state
}

define <4 x i16> @poison_coefficient(<4 x i16> %x) strictfp "target-features"="+neon" {
; CHECK-LABEL: @poison_coefficient(
; CHECK: ret <4 x i16> %word
  %wide = sext <4 x i16> %x to <4 x i32>
  %product = mul <4 x i32> %wide, <i32 512, i32 poison, i32 512, i32 512>
  %biased = add <4 x i32> %product, splat (i32 16384)
  %q = ashr <4 x i32> %biased, splat (i32 15)
  %word = trunc <4 x i32> %q to <4 x i16>
  ret <4 x i16> %word
}

declare void @llvm.set.fpenv.i64(i64)
declare i64 @llvm.get.fpenv.i64()
