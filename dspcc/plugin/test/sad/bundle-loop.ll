; RUN: opt -verify-each -load-pass-plugin=%plugin -passes=dsp-late -mtriple=x86_64 -mattr=+sse2 -S %s | FileCheck %s

define i32 @sum(ptr %ap, ptr %bp, ptr %repeat) {
; CHECK-LABEL: @sum(
; CHECK: %s = phi <16 x i32> [ zeroinitializer, %entry ], [ %next, %loop ]
; CHECK: %res = call i32 @llvm.vector.reduce.add.v16i32(<16 x i32> %next) [ "user.foo"() ]
; CHECK-NEXT: ret i32 %res
entry:
  br label %loop

loop:
  %s = phi <16 x i32> [ zeroinitializer, %entry ], [ %next, %loop ]
  %a = load volatile <16 x i8>, ptr %ap, align 1
  %b = load volatile <16 x i8>, ptr %bp, align 1
  %again = load volatile i1, ptr %repeat
  %wa = zext <16 x i8> %a to <16 x i32>
  %wb = zext <16 x i8> %b to <16 x i32>
  %sub = sub <16 x i32> %wa, %wb
  %abs = call <16 x i32> @llvm.abs.v16i32(<16 x i32> %sub, i1 true)
  %next = add <16 x i32> %s, %abs
  br i1 %again, label %loop, label %exit

exit:
  %res = call i32 @llvm.vector.reduce.add.v16i32(<16 x i32> %next) [ "user.foo"() ]
  ret i32 %res
}

declare <16 x i32> @llvm.abs.v16i32(<16 x i32>, i1 immarg)
declare i32 @llvm.vector.reduce.add.v16i32(<16 x i32>)
