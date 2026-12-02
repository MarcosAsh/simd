; RUN: split-file %s %t
; RUN: opt -mtriple=aarch64-linux-gnu -load-pass-plugin=%plugin -passes=dsp-late -S %t/arm.ll | FileCheck %s --check-prefix=ARM
; RUN: opt -mtriple=x86_64-linux-gnu -load-pass-plugin=%plugin -passes=dsp-late -S %t/x86.ll | FileCheck %s --check-prefix=X86

;--- arm.ll
define <8 x i8> @wrapping_bias(<8 x i16> %x) "target-features"="+neon" {
; ARM-LABEL: @wrapping_bias(
; ARM-NEXT:    %bias = add <8 x i16> %x, splat (i16 128)
; ARM-NEXT:    %hi = lshr
  %bias = add <8 x i16> %x, splat (i16 128)
  %hi = lshr <8 x i16> %bias, splat (i16 8)
  %sum = add nuw <8 x i16> %bias, %hi
  %out = lshr <8 x i16> %sum, splat (i16 8)
  %byte = trunc nuw <8 x i16> %out to <8 x i8>
  ret <8 x i8> %byte
}

;--- x86.ll
define <32 x i8> @split_products(<32 x i8> %a, <32 x i8> %b, <32 x i8> %c, <32 x i8> %d) "target-features"="+avx2" {
; X86-LABEL: @split_products(
; X86-DAG: [[A:%.*]] = freeze <32 x i8> %a
; X86-DAG: [[B:%.*]] = freeze <32 x i8> %b
; X86-DAG: [[C:%.*]] = freeze <32 x i8> %c
; X86-DAG: [[D:%.*]] = freeze <32 x i8> %d
; X86-DAG: shufflevector <32 x i8> [[A]],
; X86-DAG: shufflevector <32 x i8> [[B]],
; X86-DAG: shufflevector <32 x i8> [[C]],
; X86-DAG: shufflevector <32 x i8> [[D]],
; X86: call <16 x i16> @llvm.x86.avx2.pmulhu.w
; X86-DAG: shufflevector <32 x i8> [[A]],
; X86-DAG: shufflevector <32 x i8> [[B]],
; X86-DAG: shufflevector <32 x i8> [[C]],
; X86-DAG: shufflevector <32 x i8> [[D]],
; X86: call <32 x i8> @llvm.x86.avx2.packuswb
  %aw = zext <32 x i8> %a to <32 x i16>
  %bw = zext <32 x i8> %b to <32 x i16>
  %cw = zext <32 x i8> %c to <32 x i16>
  %dw = zext <32 x i8> %d to <32 x i16>
  %p = mul <32 x i16> %aw, %bw
  %q = mul <32 x i16> %cw, %dw
  %total = add <32 x i16> %p, %q
  %bias = add <32 x i16> %total, splat (i16 128)
  %wide = zext <32 x i16> %bias to <32 x i32>
  %scaled = mul <32 x i32> %wide, splat (i32 257)
  %out = lshr <32 x i32> %scaled, splat (i32 16)
  %byte = trunc nuw <32 x i32> %out to <32 x i8>
  ret <32 x i8> %byte
}

define <32 x i8> @wrapping_scale(<32 x i8> %a, <32 x i8> %b) "target-features"="+avx2" {
; X86-LABEL: @wrapping_scale(
; X86:         %scaled = mul <32 x i24>
; X86:         %byte = trunc nuw <32 x i24> %out to <32 x i8>
  %x = zext <32 x i8> %a to <32 x i16>
  %y = zext <32 x i8> %b to <32 x i16>
  %p = mul <32 x i16> %x, %y
  %q = mul <32 x i16> %x, %x
  %total = add <32 x i16> %p, %q
  %bias = add <32 x i16> %total, splat (i16 128)
  %wide = zext <32 x i16> %bias to <32 x i24>
  %scaled = mul <32 x i24> %wide, splat (i24 257)
  %out = lshr <32 x i24> %scaled, splat (i24 16)
  %byte = trunc nuw <32 x i24> %out to <32 x i8>
  ret <32 x i8> %byte
}

define <32 x i8> @wrapping_trunc(<32 x i8> %a, <32 x i8> %b) "target-features"="+avx2" {
; X86-LABEL: @wrapping_trunc(
; X86:         %scaled = mul <32 x i32>
; X86:         %byte = trunc <32 x i32> %out to <32 x i8>
  %x = zext <32 x i8> %a to <32 x i16>
  %y = zext <32 x i8> %b to <32 x i16>
  %p = mul <32 x i16> %x, %y
  %q = mul <32 x i16> %x, %x
  %total = add <32 x i16> %p, %q
  %bias = add <32 x i16> %total, splat (i16 128)
  %wide = zext <32 x i16> %bias to <32 x i32>
  %scaled = mul <32 x i32> %wide, splat (i32 257)
  %out = lshr <32 x i32> %scaled, splat (i32 16)
  %byte = trunc <32 x i32> %out to <32 x i8>
  ret <32 x i8> %byte
}
