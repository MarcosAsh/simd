; ModuleID = '<stdin>'
source_filename = "src/libavcodec/vp9dsp_8bpp.c"
target datalayout = "e-m:e-p270:32:32-p271:32:32-p272:64:64-i64:64-i128:128-f80:128-n8:16:32:64-S128"
target triple = "x86_64-pc-linux-gnu"

; Function Attrs: nofree norecurse nosync nounwind memory(argmem: readwrite) uwtable
define hidden void @tm_16x16_c(ptr noalias noundef writeonly captures(none) %0, i64 noundef %1, ptr noundef readonly captures(none) %2, ptr noundef readonly captures(none) %3) #0 {
  %5 = getelementptr inbounds i8, ptr %3, i64 -1
  %6 = load i8, ptr %5, align 1, !tbaa !8
  %7 = zext i8 %6 to i32
  %8 = load i8, ptr %3, align 1, !tbaa !8
  %9 = zext i8 %8 to i32
  %10 = getelementptr inbounds nuw i8, ptr %3, i64 1
  %11 = load i8, ptr %10, align 1, !tbaa !8
  %12 = zext i8 %11 to i32
  %13 = getelementptr inbounds nuw i8, ptr %3, i64 2
  %14 = load i8, ptr %13, align 1, !tbaa !8
  %15 = zext i8 %14 to i32
  %16 = getelementptr inbounds nuw i8, ptr %3, i64 3
  %17 = load i8, ptr %16, align 1, !tbaa !8
  %18 = zext i8 %17 to i32
  %19 = getelementptr inbounds nuw i8, ptr %3, i64 4
  %20 = load i8, ptr %19, align 1, !tbaa !8
  %21 = zext i8 %20 to i32
  %22 = getelementptr inbounds nuw i8, ptr %3, i64 5
  %23 = load i8, ptr %22, align 1, !tbaa !8
  %24 = zext i8 %23 to i32
  %25 = getelementptr inbounds nuw i8, ptr %3, i64 6
  %26 = load i8, ptr %25, align 1, !tbaa !8
  %27 = zext i8 %26 to i32
  %28 = getelementptr inbounds nuw i8, ptr %3, i64 7
  %29 = load i8, ptr %28, align 1, !tbaa !8
  %30 = zext i8 %29 to i32
  %31 = getelementptr inbounds nuw i8, ptr %3, i64 8
  %32 = load i8, ptr %31, align 1, !tbaa !8
  %33 = zext i8 %32 to i32
  %34 = getelementptr inbounds nuw i8, ptr %3, i64 9
  %35 = load i8, ptr %34, align 1, !tbaa !8
  %36 = zext i8 %35 to i32
  %37 = getelementptr inbounds nuw i8, ptr %3, i64 10
  %38 = load i8, ptr %37, align 1, !tbaa !8
  %39 = zext i8 %38 to i32
  %40 = getelementptr inbounds nuw i8, ptr %3, i64 11
  %41 = load i8, ptr %40, align 1, !tbaa !8
  %42 = zext i8 %41 to i32
  %43 = getelementptr inbounds nuw i8, ptr %3, i64 12
  %44 = load i8, ptr %43, align 1, !tbaa !8
  %45 = zext i8 %44 to i32
  %46 = getelementptr inbounds nuw i8, ptr %3, i64 13
  %47 = load i8, ptr %46, align 1, !tbaa !8
  %48 = zext i8 %47 to i32
  %49 = getelementptr inbounds nuw i8, ptr %3, i64 14
  %50 = load i8, ptr %49, align 1, !tbaa !8
  %51 = zext i8 %50 to i32
  %52 = getelementptr inbounds nuw i8, ptr %3, i64 15
  %53 = load i8, ptr %52, align 1, !tbaa !8
  %54 = zext i8 %53 to i32
  br label %55

55:                                               ; preds = %55, %4
  %56 = phi i64 [ 0, %4 ], [ %175, %55 ]
  %57 = phi ptr [ %0, %4 ], [ %174, %55 ]
  %58 = sub nuw nsw i64 15, %56
  %59 = getelementptr inbounds nuw i8, ptr %2, i64 %58
  %60 = load i8, ptr %59, align 1, !tbaa !8
  %61 = zext i8 %60 to i32
  %62 = sub nsw i32 %61, %7
  %63 = add nsw i32 %62, %9
  %64 = icmp ult i32 %63, 256
  %65 = icmp sgt i32 %63, -1
  %66 = sext i1 %65 to i8
  %67 = trunc nuw i32 %63 to i8
  %68 = select i1 %64, i8 %67, i8 %66
  store i8 %68, ptr %57, align 1, !tbaa !8
  %69 = add nsw i32 %62, %12
  %70 = icmp ult i32 %69, 256
  %71 = icmp sgt i32 %69, -1
  %72 = sext i1 %71 to i8
  %73 = trunc nuw i32 %69 to i8
  %74 = select i1 %70, i8 %73, i8 %72
  %75 = getelementptr inbounds nuw i8, ptr %57, i64 1
  store i8 %74, ptr %75, align 1, !tbaa !8
  %76 = add nsw i32 %62, %15
  %77 = icmp ult i32 %76, 256
  %78 = icmp sgt i32 %76, -1
  %79 = sext i1 %78 to i8
  %80 = trunc nuw i32 %76 to i8
  %81 = select i1 %77, i8 %80, i8 %79
  %82 = getelementptr inbounds nuw i8, ptr %57, i64 2
  store i8 %81, ptr %82, align 1, !tbaa !8
  %83 = add nsw i32 %62, %18
  %84 = icmp ult i32 %83, 256
  %85 = icmp sgt i32 %83, -1
  %86 = sext i1 %85 to i8
  %87 = trunc nuw i32 %83 to i8
  %88 = select i1 %84, i8 %87, i8 %86
  %89 = getelementptr inbounds nuw i8, ptr %57, i64 3
  store i8 %88, ptr %89, align 1, !tbaa !8
  %90 = add nsw i32 %62, %21
  %91 = icmp ult i32 %90, 256
  %92 = icmp sgt i32 %90, -1
  %93 = sext i1 %92 to i8
  %94 = trunc nuw i32 %90 to i8
  %95 = select i1 %91, i8 %94, i8 %93
  %96 = getelementptr inbounds nuw i8, ptr %57, i64 4
  store i8 %95, ptr %96, align 1, !tbaa !8
  %97 = add nsw i32 %62, %24
  %98 = icmp ult i32 %97, 256
  %99 = icmp sgt i32 %97, -1
  %100 = sext i1 %99 to i8
  %101 = trunc nuw i32 %97 to i8
  %102 = select i1 %98, i8 %101, i8 %100
  %103 = getelementptr inbounds nuw i8, ptr %57, i64 5
  store i8 %102, ptr %103, align 1, !tbaa !8
  %104 = add nsw i32 %62, %27
  %105 = icmp ult i32 %104, 256
  %106 = icmp sgt i32 %104, -1
  %107 = sext i1 %106 to i8
  %108 = trunc nuw i32 %104 to i8
  %109 = select i1 %105, i8 %108, i8 %107
  %110 = getelementptr inbounds nuw i8, ptr %57, i64 6
  store i8 %109, ptr %110, align 1, !tbaa !8
  %111 = add nsw i32 %62, %30
  %112 = icmp ult i32 %111, 256
  %113 = icmp sgt i32 %111, -1
  %114 = sext i1 %113 to i8
  %115 = trunc nuw i32 %111 to i8
  %116 = select i1 %112, i8 %115, i8 %114
  %117 = getelementptr inbounds nuw i8, ptr %57, i64 7
  store i8 %116, ptr %117, align 1, !tbaa !8
  %118 = add nsw i32 %62, %33
  %119 = icmp ult i32 %118, 256
  %120 = icmp sgt i32 %118, -1
  %121 = sext i1 %120 to i8
  %122 = trunc nuw i32 %118 to i8
  %123 = select i1 %119, i8 %122, i8 %121
  %124 = getelementptr inbounds nuw i8, ptr %57, i64 8
  store i8 %123, ptr %124, align 1, !tbaa !8
  %125 = add nsw i32 %62, %36
  %126 = icmp ult i32 %125, 256
  %127 = icmp sgt i32 %125, -1
  %128 = sext i1 %127 to i8
  %129 = trunc nuw i32 %125 to i8
  %130 = select i1 %126, i8 %129, i8 %128
  %131 = getelementptr inbounds nuw i8, ptr %57, i64 9
  store i8 %130, ptr %131, align 1, !tbaa !8
  %132 = add nsw i32 %62, %39
  %133 = icmp ult i32 %132, 256
  %134 = icmp sgt i32 %132, -1
  %135 = sext i1 %134 to i8
  %136 = trunc nuw i32 %132 to i8
  %137 = select i1 %133, i8 %136, i8 %135
  %138 = getelementptr inbounds nuw i8, ptr %57, i64 10
  store i8 %137, ptr %138, align 1, !tbaa !8
  %139 = add nsw i32 %62, %42
  %140 = icmp ult i32 %139, 256
  %141 = icmp sgt i32 %139, -1
  %142 = sext i1 %141 to i8
  %143 = trunc nuw i32 %139 to i8
  %144 = select i1 %140, i8 %143, i8 %142
  %145 = getelementptr inbounds nuw i8, ptr %57, i64 11
  store i8 %144, ptr %145, align 1, !tbaa !8
  %146 = add nsw i32 %62, %45
  %147 = icmp ult i32 %146, 256
  %148 = icmp sgt i32 %146, -1
  %149 = sext i1 %148 to i8
  %150 = trunc nuw i32 %146 to i8
  %151 = select i1 %147, i8 %150, i8 %149
  %152 = getelementptr inbounds nuw i8, ptr %57, i64 12
  store i8 %151, ptr %152, align 1, !tbaa !8
  %153 = add nsw i32 %62, %48
  %154 = icmp ult i32 %153, 256
  %155 = icmp sgt i32 %153, -1
  %156 = sext i1 %155 to i8
  %157 = trunc nuw i32 %153 to i8
  %158 = select i1 %154, i8 %157, i8 %156
  %159 = getelementptr inbounds nuw i8, ptr %57, i64 13
  store i8 %158, ptr %159, align 1, !tbaa !8
  %160 = add nsw i32 %62, %51
  %161 = icmp ult i32 %160, 256
  %162 = icmp sgt i32 %160, -1
  %163 = sext i1 %162 to i8
  %164 = trunc nuw i32 %160 to i8
  %165 = select i1 %161, i8 %164, i8 %163
  %166 = getelementptr inbounds nuw i8, ptr %57, i64 14
  store i8 %165, ptr %166, align 1, !tbaa !8
  %167 = add nsw i32 %62, %54
  %168 = icmp ult i32 %167, 256
  %169 = icmp sgt i32 %167, -1
  %170 = sext i1 %169 to i8
  %171 = trunc nuw i32 %167 to i8
  %172 = select i1 %168, i8 %171, i8 %170
  %173 = getelementptr inbounds nuw i8, ptr %57, i64 15
  store i8 %172, ptr %173, align 1, !tbaa !8
  %174 = getelementptr inbounds i8, ptr %57, i64 %1
  %175 = add nuw nsw i64 %56, 1
  %176 = icmp eq i64 %175, 16
  br i1 %176, label %177, label %55, !llvm.loop !11

177:                                              ; preds = %55
  ret void
}

attributes #0 = { nofree norecurse nosync nounwind memory(argmem: readwrite) uwtable "min-legal-vector-width"="0" "no-signed-zeros-fp-math"="true" "no-trapping-math"="true" "stack-protector-buffer-size"="8" "target-cpu"="meteorlake" "target-features"="+64bit,+adx,+aes,+avx,+avx2,+avxvnni,+bmi,+bmi2,+clflushopt,+clwb,+cmov,+crc32,+cx16,+cx8,+f16c,+fma,+fsgsbase,+fxsr,+gfni,+hreset,+invpcid,+lzcnt,+mmx,+movbe,+movdir64b,+movdiri,+pclmul,+pku,+popcnt,+prfchw,+ptwrite,+rdpid,+rdrnd,+rdseed,+sahf,+serialize,+sha,+shstk,+sse,+sse2,+sse3,+sse4.1,+sse4.2,+ssse3,+vaes,+vpclmulqdq,+waitpkg,+x87,+xsave,+xsavec,+xsaveopt,+xsaves,-amx-avx512,-amx-bf16,-amx-complex,-amx-fp16,-amx-fp8,-amx-int8,-amx-movrs,-amx-tf32,-amx-tile,-amx-transpose,-avx10.1-256,-avx10.1-512,-avx10.2-256,-avx10.2-512,-avx512bf16,-avx512bitalg,-avx512bw,-avx512cd,-avx512dq,-avx512f,-avx512fp16,-avx512ifma,-avx512vbmi,-avx512vbmi2,-avx512vl,-avx512vnni,-avx512vp2intersect,-avx512vpopcntdq,-avxifma,-avxneconvert,-avxvnniint16,-avxvnniint8,-ccmp,-cf,-cldemote,-clzero,-cmpccxadd,-egpr,-enqcmd,-fma4,-kl,-lwp,-movrs,-mwaitx,-ndd,-nf,-pconfig,-ppx,-prefetchi,-push2pop2,-raoint,-rdpru,-rtm,-sgx,-sha512,-sm3,-sm4,-sse4a,-tbm,-tsxldtrk,-uintr,-usermsr,-wbnoinvd,-widekl,-xop,-zu" }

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
!11 = distinct !{!11, !12}
!12 = !{!"llvm.loop.mustprogress"}
