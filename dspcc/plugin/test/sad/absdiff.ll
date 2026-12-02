; RUN: opt -load-pass-plugin=%plugin -passes=dsp-late -mtriple=aarch64-linux-gnu -mattr=+neon -S "%s" | FileCheck "%s"
; RUN: opt -load-pass-plugin=%plugin -passes=dsp-late -mtriple=aarch64-linux-gnu -mattr=-neon -S "%s" | FileCheck "%s" --check-prefix=KEEP --implicit-check-not=llvm.aarch64.neon.uabd
; RUN: opt -load-pass-plugin=%plugin -passes=dsp-late -mtriple=x86_64-linux-gnu -mattr=+avx2 -S "%s" | FileCheck "%s" --check-prefix=KEEP --implicit-check-not=llvm.aarch64.neon.uabd
; RUN: opt -load-pass-plugin=%plugin -passes='forceattrs,function(dsp-late)' -force-attribute=noimplicitfloat -mtriple=aarch64 -mattr=+neon -S "%s" | FileCheck "%s" --check-prefix=KEEP --implicit-check-not=llvm.aarch64.neon.uabd

define <16 x i8> @bytes16(<16 x i8> %a, <16 x i8> %b) {
; CHECK-LABEL: @bytes16(
; CHECK-NEXT:    [[D:%.*]] = call <16 x i8> @llvm.aarch64.neon.uabd.v16i8(<16 x i8> %a, <16 x i8> %b)
; CHECK-NEXT:    ret <16 x i8> [[D]]
; KEEP-LABEL: @bytes16(
; KEEP:          %byte = trunc nuw <16 x i32> %abs to <16 x i8>
  %x = zext <16 x i8> %a to <16 x i32>
  %y = zext <16 x i8> %b to <16 x i32>
  %diff = sub nsw <16 x i32> %x, %y
  %abs = call <16 x i32> @llvm.abs.v16i32(<16 x i32> %diff, i1 true)
  %byte = trunc nuw <16 x i32> %abs to <16 x i8>
  ret <16 x i8> %byte
}

define <8 x i8> @bytes8(<8 x i8> %a, <8 x i8> %b) {
; CHECK-LABEL: @bytes8(
; CHECK-NEXT:    [[D:%.*]] = call <8 x i8> @llvm.aarch64.neon.uabd.v8i8(<8 x i8> %a, <8 x i8> %b)
; CHECK-NEXT:    ret <8 x i8> [[D]]
  %x = zext <8 x i8> %a to <8 x i32>
  %y = zext <8 x i8> %b to <8 x i32>
  %diff = sub <8 x i32> %x, %y
  %abs = call <8 x i32> @llvm.abs.v8i32(<8 x i32> %diff, i1 false)
  %byte = trunc <8 x i32> %abs to <8 x i8>
  ret <8 x i8> %byte
}

define <4 x i8> @bytes4(<4 x i8> %a, <4 x i8> %b) {
; CHECK-LABEL: @bytes4(
; CHECK:         [[D:%.*]] = call <8 x i8> @llvm.aarch64.neon.uabd.v8i8(
; CHECK-NEXT:    [[F:%.*]] = freeze <8 x i8> [[D]]
; CHECK-NEXT:    [[P:%.*]] = bitcast <8 x i8> [[F]] to <2 x i32>
; CHECK-NEXT:    [[W:%.*]] = extractelement <2 x i32> [[P]], i64 0
; CHECK-NEXT:    [[R:%.*]] = bitcast i32 [[W]] to <4 x i8>
; CHECK-NEXT:    ret <4 x i8> [[R]]
  %x = zext <4 x i8> %a to <4 x i32>
  %y = zext <4 x i8> %b to <4 x i32>
  %diff = sub <4 x i32> %x, %y
  %abs = call <4 x i32> @llvm.abs.v4i32(<4 x i32> %diff, i1 true)
  %byte = trunc <4 x i32> %abs to <4 x i8>
  ret <4 x i8> %byte
}

define <8 x i8> @signed_byte(<8 x i8> %a, <8 x i8> %b) {
; CHECK-LABEL: @signed_byte(
; CHECK-NOT:     llvm.aarch64.neon.uabd
; CHECK:         ret <8 x i8> %byte
  %x = sext <8 x i8> %a to <8 x i32>
  %y = zext <8 x i8> %b to <8 x i32>
  %diff = sub <8 x i32> %x, %y
  %abs = call <8 x i32> @llvm.abs.v8i32(<8 x i32> %diff, i1 true)
  %byte = trunc <8 x i32> %abs to <8 x i8>
  ret <8 x i8> %byte
}

define <8 x i8> @word_operand(<8 x i8> %a, <8 x i16> %b) {
; CHECK-LABEL: @word_operand(
; CHECK-NOT:     llvm.aarch64.neon.uabd
; CHECK:         ret <8 x i8> %byte
  %x = zext <8 x i8> %a to <8 x i32>
  %y = zext <8 x i16> %b to <8 x i32>
  %diff = sub <8 x i32> %x, %y
  %abs = call <8 x i32> @llvm.abs.v8i32(<8 x i32> %diff, i1 true)
  %byte = trunc <8 x i32> %abs to <8 x i8>
  ret <8 x i8> %byte
}

declare <16 x i32> @llvm.abs.v16i32(<16 x i32>, i1 immarg)
declare <8 x i32> @llvm.abs.v8i32(<8 x i32>, i1 immarg)
declare <4 x i32> @llvm.abs.v4i32(<4 x i32>, i1 immarg)
