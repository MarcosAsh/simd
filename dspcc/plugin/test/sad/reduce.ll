; RUN: opt -verify-each -load-pass-plugin=%plugin -passes=dsp-late -mtriple=x86_64 -mattr=+avx2 -S %s | FileCheck %s --check-prefixes=AVX,X86,FOLD,NEG
; RUN: opt -verify-each -load-pass-plugin=%plugin -passes=dsp-late -mtriple=x86_64 -mattr=+sse2,-avx2 -S %s | FileCheck %s --check-prefixes=SSE,X86,FOLD,NEG
; RUN: opt -verify-each -load-pass-plugin=%plugin -passes=dsp-late -mtriple=aarch64 -mattr=+neon -S %s | FileCheck %s --check-prefixes=ARM,FOLD,NEG
; RUN: opt -verify-each -load-pass-plugin=%plugin -passes=dsp-late -mtriple=x86_64 -mattr=-sse2 -S %s | FileCheck %s --check-prefix=KEEP --implicit-check-not=psad
; RUN: sed 's/i1 %again) {/i1 %again) "aarch64_pstate_sm_enabled" {/' %s | opt -verify-each -load-pass-plugin=%plugin -passes=dsp-late -mtriple=aarch64 -mattr=+sme -S -o %t.streaming.ll
; RUN: FileCheck %s --check-prefix=KEEP --implicit-check-not=llvm.aarch64.neon < %t.streaming.ll
; RUN: llc %t.streaming.ll -o %t.s

define i32 @two_parts(<16 x i8> %a, <16 x i8> %b, <16 x i8> %c, i1 %again) {
; FOLD-LABEL: @two_parts(
; FOLD-NOT:   phi <16 x i32>
; FOLD-NOT:   call <16 x i32> @llvm.abs
; AVX:        call <4 x i64> @llvm.x86.avx2.psad.bw(
; SSE-COUNT-2: call <2 x i64> @llvm.x86.sse2.psad.bw(
; ARM:        call <16 x i8> @llvm.aarch64.neon.uabd.v16i8(
; ARM:        call <8 x i16> @llvm.aarch64.neon.uaddlp
; ARM:        call <4 x i32> @llvm.aarch64.neon.uaddlp
; X86:        [[WIDE:%.*]] = call i64 @llvm.vector.reduce.add.
; X86-NEXT:   [[SUM:%.*]] = trunc i64 [[WIDE]] to i32
; X86-NEXT:   ret i32 [[SUM]]
; ARM:        [[SUM:%.*]] = call i32 @llvm.vector.reduce.add.v4i32(
; ARM-NEXT:   ret i32 [[SUM]]
; KEEP-LABEL: @two_parts(
; KEEP:       %sum = call i32 @llvm.vector.reduce.add.v16i32(
entry:
  br label %loop
loop:
  %lo = phi <16 x i32> [ zeroinitializer, %entry ], [ %next.lo, %loop ]
  %hi = phi <16 x i32> [ zeroinitializer, %entry ], [ %next.hi, %loop ]
  %x = zext <16 x i8> %a to <16 x i32>
  %y = zext <16 x i8> %b to <16 x i32>
  %z = zext <16 x i8> %c to <16 x i32>
  %xy = sub <16 x i32> %x, %y
  %xz = sub <16 x i32> %x, %z
  %d1 = call <16 x i32> @llvm.abs.v16i32(<16 x i32> %xy, i1 true)
  %d2 = call <16 x i32> @llvm.abs.v16i32(<16 x i32> %xz, i1 false)
  %next.lo = add <16 x i32> %lo, %d1
  %next.hi = add <16 x i32> %hi, %d2
  br i1 %again, label %loop, label %exit
exit:
  %both = add <16 x i32> %next.lo, %next.hi
  %sum = call i32 @llvm.vector.reduce.add.v16i32(<16 x i32> %both)
  ret i32 %sum
}

define <4 x i32> @unsafe_reductions(<16 x i8> %a, <16 x i8> %b,
                                    <16 x i32> %seed, ptr %out, i1 %again) {
; NEG-LABEL: @unsafe_reductions(
; NEG-NOT:   call {{.*}}@llvm.{{x86|aarch64}}
; NEG:       ret <4 x i32>
entry:
  br label %loop
loop:
  %seeded = phi <16 x i32> [ %seed, %entry ], [ %s, %loop ]
  %observed = phi <16 x i32> [ zeroinitializer, %entry ], [ %p, %loop ]
  %posted = phi <16 x i32> [ zeroinitializer, %entry ], [ %q, %loop ]
  %sad = phi <16 x i32> [ zeroinitializer, %entry ], [ %t, %loop ]
  %signed = phi <16 x i32> [ zeroinitializer, %entry ], [ %u, %loop ]
  %x = zext <16 x i8> %a to <16 x i32>
  %y = zext <16 x i8> %b to <16 x i32>
  %sub = sub <16 x i32> %x, %y
  %abs = call <16 x i32> @llvm.abs.v16i32(<16 x i32> %sub, i1 true)
  %s = add <16 x i32> %seeded, %abs
  %p = add <16 x i32> %observed, %abs
  %q = add <16 x i32> %posted, %abs
  %t = add <16 x i32> %sad, %abs
  %u = add <16 x i32> %signed, %sub
  store volatile <16 x i32> %observed, ptr %out
  store volatile <16 x i32> %q, ptr %out
  br i1 %again, label %loop, label %exit
exit:
  %mixed = add <16 x i32> %t, %u
  %s0 = call i32 @llvm.vector.reduce.add.v16i32(<16 x i32> %s)
  %s1 = call i32 @llvm.vector.reduce.add.v16i32(<16 x i32> %p)
  %s2 = call i32 @llvm.vector.reduce.add.v16i32(<16 x i32> %q)
  %s3 = call i32 @llvm.vector.reduce.add.v16i32(<16 x i32> %mixed)
  %r0 = insertelement <4 x i32> poison, i32 %s0, i32 0
  %r1 = insertelement <4 x i32> %r0, i32 %s1, i32 1
  %r2 = insertelement <4 x i32> %r1, i32 %s2, i32 2
  %r3 = insertelement <4 x i32> %r2, i32 %s3, i32 3
  ret <4 x i32> %r3
}

declare <16 x i32> @llvm.abs.v16i32(<16 x i32>, i1 immarg)
declare i32 @llvm.vector.reduce.add.v16i32(<16 x i32>)
