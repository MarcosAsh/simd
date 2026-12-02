; RUN: opt -mtriple=x86_64-linux-gnu -mattr=+avx2 -load-pass-plugin=%plugin -passes=dsp-late -S %s | FileCheck %s --check-prefix=PACKED
; RUN: opt -mtriple=x86_64-linux-gnu -mattr=-avx -load-pass-plugin=%plugin -passes=dsp-late -S %s | FileCheck %s --check-prefix=SPLIT

define <32 x i8> @filter(<32 x i8> %a, <32 x i8> %b, <32 x i8> %c) {
; PACKED-LABEL: @filter(
; PACKED: xor <32 x i8> %a, splat (i8 -1)
; PACKED: lshr <32 x i16> {{.*}}, splat (i16 1)
; SPLIT-LABEL: @filter(
; SPLIT: %q = lshr <32 x i16> %sum, splat (i16 2)
  %x = zext <32 x i8> %a to <32 x i16>
  %y = zext <32 x i8> %b to <32 x i16>
  %z = zext <32 x i8> %c to <32 x i16>
  %center = shl <32 x i16> %y, splat (i16 1)
  %bias = add <32 x i16> %x, splat (i16 2)
  %ab = add <32 x i16> %bias, %center
  %sum = add <32 x i16> %ab, %z
  %q = lshr <32 x i16> %sum, splat (i16 2)
  %out = trunc <32 x i16> %q to <32 x i8>
  ret <32 x i8> %out
}

define <32 x i8> @avg4(<32 x i8> %a, <32 x i8> %b, <32 x i8> %c, <32 x i8> %d) {
; PACKED-LABEL: @avg4(
; PACKED: freeze <32 x i8> %a
; PACKED: and <32 x i8> {{.*}}, splat (i8 1)
; PACKED: sub <32 x i8>
; SPLIT-LABEL: @avg4(
; SPLIT: %q = lshr <32 x i16> %sum, splat (i16 2)
  %aw = zext <32 x i8> %a to <32 x i16>
  %bw = zext <32 x i8> %b to <32 x i16>
  %cw = zext <32 x i8> %c to <32 x i16>
  %dw = zext <32 x i8> %d to <32 x i16>
  %bias = add <32 x i16> %aw, splat (i16 2)
  %ab = add <32 x i16> %bias, %bw
  %abc = add <32 x i16> %ab, %cw
  %sum = add <32 x i16> %abc, %dw
  %q = lshr <32 x i16> %sum, splat (i16 2)
  %out = trunc <32 x i16> %q to <32 x i8>
  ret <32 x i8> %out
}

define <8 x i8> @half_register(<8 x i8> %a, <8 x i8> %b, <8 x i8> %c) {
; PACKED-LABEL: @half_register(
; PACKED: %q = lshr <8 x i16> %sum, splat (i16 2)
; SPLIT-LABEL: @half_register(
; SPLIT: %q = lshr <8 x i16> %sum, splat (i16 2)
  %x = zext <8 x i8> %a to <8 x i16>
  %y = zext <8 x i8> %b to <8 x i16>
  %z = zext <8 x i8> %c to <8 x i16>
  %center = shl <8 x i16> %y, splat (i16 1)
  %bias = add <8 x i16> %x, splat (i16 2)
  %ab = add <8 x i16> %bias, %center
  %sum = add <8 x i16> %ab, %z
  %q = lshr <8 x i16> %sum, splat (i16 2)
  %out = trunc <8 x i16> %q to <8 x i8>
  ret <8 x i8> %out
}
