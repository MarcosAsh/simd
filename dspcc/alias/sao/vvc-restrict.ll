; ModuleID = 'dspcc/alias/sao/vvc-restrict.bc'
source_filename = "src/libavcodec/vvc/dsp.c"
target datalayout = "e-m:e-p270:32:32-p271:32:32-p272:64:64-i64:64-i128:128-f80:128-n8:16:32:64-S128"
target triple = "x86_64-pc-linux-gnu"

@sao_edge_filter_8.edge_idx = internal unnamed_addr constant [5 x i8] c"\01\02\00\03\04", align 1
@sao_edge_filter_8.pos = internal unnamed_addr constant [4 x [2 x [2 x i8]]] [[2 x [2 x i8]] [[2 x i8] c"\FF\00", [2 x i8] c"\01\00"], [2 x [2 x i8]] [[2 x i8] c"\00\FF", [2 x i8] c"\00\01"], [2 x [2 x i8]] [[2 x i8] c"\FF\FF", [2 x i8] c"\01\01"], [2 x [2 x i8]] [[2 x i8] c"\01\FF", [2 x i8] c"\FF\01"]], align 16

; Function Attrs: nofree norecurse nosync nounwind memory(argmem: readwrite) uwtable
define hidden void @sao_edge_filter_8(ptr noundef writeonly captures(none) %0, ptr noundef readonly captures(none) %1, i64 noundef %2, ptr noalias noundef readonly captures(none) %3, i32 noundef %4, i32 noundef %5, i32 noundef %6) #0 {
  %8 = sext i32 %4 to i64
  %9 = getelementptr inbounds [4 x [2 x [2 x i8]]], ptr @sao_edge_filter_8.pos, i64 0, i64 %8
  %10 = load i8, ptr %9, align 4, !tbaa !8
  %11 = sext i8 %10 to i64
  %12 = getelementptr inbounds nuw i8, ptr %9, i64 1
  %13 = load i8, ptr %12, align 1, !tbaa !8
  %14 = sext i8 %13 to i64
  %15 = mul nsw i64 %14, 320
  %16 = getelementptr inbounds nuw i8, ptr %9, i64 2
  %17 = load i8, ptr %16, align 2, !tbaa !8
  %18 = sext i8 %17 to i64
  %19 = getelementptr inbounds nuw i8, ptr %9, i64 3
  %20 = load i8, ptr %19, align 1, !tbaa !8
  %21 = sext i8 %20 to i64
  %22 = mul nsw i64 %21, 320
  %23 = icmp sgt i32 %6, 0
  %24 = icmp sgt i32 %5, 0
  %25 = and i1 %23, %24
  br i1 %25, label %26, label %71

26:                                               ; preds = %7
  %27 = zext nneg i32 %5 to i64
  br label %28

28:                                               ; preds = %65, %26
  %29 = phi ptr [ %67, %65 ], [ %0, %26 ]
  %30 = phi ptr [ %66, %65 ], [ %1, %26 ]
  %31 = phi i32 [ %68, %65 ], [ 0, %26 ]
  %32 = getelementptr i8, ptr %30, i64 %15
  %33 = getelementptr i8, ptr %32, i64 %11
  %34 = getelementptr i8, ptr %30, i64 %22
  %35 = getelementptr i8, ptr %34, i64 %18
  br label %36

36:                                               ; preds = %36, %28
  %37 = phi i64 [ 0, %28 ], [ %63, %36 ]
  %38 = getelementptr inbounds nuw i8, ptr %30, i64 %37
  %39 = load i8, ptr %38, align 1, !tbaa !8
  %40 = zext i8 %39 to i32
  %41 = getelementptr i8, ptr %33, i64 %37
  %42 = load i8, ptr %41, align 1, !tbaa !8
  %43 = tail call i32 @llvm.ucmp.i32.i8(i8 %39, i8 %42)
  %44 = getelementptr i8, ptr %35, i64 %37
  %45 = load i8, ptr %44, align 1, !tbaa !8
  %46 = tail call i32 @llvm.ucmp.i32.i8(i8 %39, i8 %45)
  %47 = add nsw i32 %43, 2
  %48 = add nsw i32 %47, %46
  %49 = zext nneg i32 %48 to i64
  %50 = getelementptr inbounds nuw [5 x i8], ptr @sao_edge_filter_8.edge_idx, i64 0, i64 %49
  %51 = load i8, ptr %50, align 1, !tbaa !8
  %52 = zext i8 %51 to i64
  %53 = getelementptr inbounds nuw i16, ptr %3, i64 %52
  %54 = load i16, ptr %53, align 2, !tbaa !11
  %55 = sext i16 %54 to i32
  %56 = add nsw i32 %55, %40
  %57 = icmp ult i32 %56, 256
  %58 = icmp sgt i32 %56, -1
  %59 = sext i1 %58 to i8
  %60 = trunc nuw i32 %56 to i8
  %61 = select i1 %57, i8 %60, i8 %59
  %62 = getelementptr inbounds nuw i8, ptr %29, i64 %37
  store i8 %61, ptr %62, align 1, !tbaa !8
  %63 = add nuw nsw i64 %37, 1
  %64 = icmp eq i64 %63, %27
  br i1 %64, label %65, label %36, !llvm.loop !13

65:                                               ; preds = %36
  %66 = getelementptr inbounds nuw i8, ptr %30, i64 320
  %67 = getelementptr inbounds i8, ptr %29, i64 %2
  %68 = add nuw nsw i32 %31, 1
  %69 = icmp eq i32 %68, %6
  br i1 %69, label %70, label %28, !llvm.loop !15

70:                                               ; preds = %65
  br label %71

71:                                               ; preds = %70, %7
  ret void
}

; Function Attrs: nocallback nofree nosync nounwind speculatable willreturn memory(none)
declare range(i32 -1, 2) i32 @llvm.ucmp.i32.i8(i8, i8) #1

attributes #0 = { nofree norecurse nosync nounwind memory(argmem: readwrite) uwtable "min-legal-vector-width"="0" "no-signed-zeros-fp-math"="true" "no-trapping-math"="true" "stack-protector-buffer-size"="8" "target-cpu"="meteorlake" "target-features"="+64bit,+adx,+aes,+avx,+avx2,+avxvnni,+bmi,+bmi2,+clflushopt,+clwb,+cmov,+crc32,+cx16,+cx8,+f16c,+fma,+fsgsbase,+fxsr,+gfni,+hreset,+invpcid,+lzcnt,+mmx,+movbe,+movdir64b,+movdiri,+pclmul,+pku,+popcnt,+prfchw,+ptwrite,+rdpid,+rdrnd,+rdseed,+sahf,+serialize,+sha,+shstk,+sse,+sse2,+sse3,+sse4.1,+sse4.2,+ssse3,+vaes,+vpclmulqdq,+waitpkg,+x87,+xsave,+xsavec,+xsaveopt,+xsaves,-amx-avx512,-amx-bf16,-amx-complex,-amx-fp16,-amx-fp8,-amx-int8,-amx-movrs,-amx-tf32,-amx-tile,-amx-transpose,-avx10.1-256,-avx10.1-512,-avx10.2-256,-avx10.2-512,-avx512bf16,-avx512bitalg,-avx512bw,-avx512cd,-avx512dq,-avx512f,-avx512fp16,-avx512ifma,-avx512vbmi,-avx512vbmi2,-avx512vl,-avx512vnni,-avx512vp2intersect,-avx512vpopcntdq,-avxifma,-avxneconvert,-avxvnniint16,-avxvnniint8,-ccmp,-cf,-cldemote,-clzero,-cmpccxadd,-egpr,-enqcmd,-fma4,-kl,-lwp,-movrs,-mwaitx,-ndd,-nf,-pconfig,-ppx,-prefetchi,-push2pop2,-raoint,-rdpru,-rtm,-sgx,-sha512,-sm3,-sm4,-sse4a,-tbm,-tsxldtrk,-uintr,-usermsr,-wbnoinvd,-widekl,-xop,-zu" }
attributes #1 = { nocallback nofree nosync nounwind speculatable willreturn memory(none) }

!llvm.module.flags = !{!0, !1, !2, !3, !4, !5, !6}
!llvm.ident = !{!7}

!0 = !{i32 7, !"Dwarf Version", i32 5}
!1 = !{i32 2, !"Debug Info Version", i32 3}
!2 = !{i32 1, !"wchar_size", i32 4}
!3 = !{i32 8, !"PIC Level", i32 2}
!4 = !{i32 7, !"uwtable", i32 2}
!5 = !{i32 1, !"override-stack-alignment", i32 16}
!6 = !{i32 7, !"debug-info-assignment-tracking", i1 true}
!7 = !{!"Ubuntu clang version 21.1.8 (6ubuntu1)"}
!8 = !{!9, !9, i64 0}
!9 = !{!"omnipotent char", !10, i64 0}
!10 = !{!"Simple C/C++ TBAA"}
!11 = !{!12, !12, i64 0}
!12 = !{!"short", !9, i64 0}
!13 = distinct !{!13, !14}
!14 = !{!"llvm.loop.mustprogress"}
!15 = distinct !{!15, !14}
