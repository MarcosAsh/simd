; ModuleID = '<stdin>'
source_filename = "src/libavcodec/vp9dsp_8bpp.c"
target datalayout = "e-m:e-p270:32:32-p271:32:32-p272:64:64-i64:64-i128:128-f80:128-n8:16:32:64-S128"
target triple = "x86_64-pc-linux-gnu"

; Function Attrs: nofree norecurse nosync nounwind memory(argmem: readwrite) uwtable
define hidden void @tm_16x16_c(ptr noundef writeonly captures(none) %0, i64 noundef %1, ptr noundef readonly captures(none) %2, ptr noundef readonly captures(none) %3) #0 {
  %5 = getelementptr inbounds i8, ptr %3, i64 -1
  %6 = load i8, ptr %5, align 1, !tbaa !8
  %7 = zext i8 %6 to i32
  %8 = getelementptr inbounds nuw i8, ptr %3, i64 1
  %9 = getelementptr inbounds nuw i8, ptr %3, i64 2
  %10 = getelementptr inbounds nuw i8, ptr %3, i64 3
  %11 = getelementptr inbounds nuw i8, ptr %3, i64 4
  %12 = getelementptr inbounds nuw i8, ptr %3, i64 5
  %13 = getelementptr inbounds nuw i8, ptr %3, i64 6
  %14 = getelementptr inbounds nuw i8, ptr %3, i64 7
  %15 = getelementptr inbounds nuw i8, ptr %3, i64 8
  %16 = getelementptr inbounds nuw i8, ptr %3, i64 9
  %17 = getelementptr inbounds nuw i8, ptr %3, i64 10
  %18 = getelementptr inbounds nuw i8, ptr %3, i64 11
  %19 = getelementptr inbounds nuw i8, ptr %3, i64 12
  %20 = getelementptr inbounds nuw i8, ptr %3, i64 13
  %21 = getelementptr inbounds nuw i8, ptr %3, i64 14
  %22 = getelementptr inbounds nuw i8, ptr %3, i64 15
  br label %23

23:                                               ; preds = %23, %4
  %24 = phi i64 [ 0, %4 ], [ %175, %23 ]
  %25 = phi ptr [ %0, %4 ], [ %174, %23 ]
  %26 = sub nuw nsw i64 15, %24
  %27 = getelementptr inbounds nuw i8, ptr %2, i64 %26
  %28 = load i8, ptr %27, align 1, !tbaa !8
  %29 = zext i8 %28 to i32
  %30 = sub nsw i32 %29, %7
  %31 = load i8, ptr %3, align 1, !tbaa !8
  %32 = zext i8 %31 to i32
  %33 = add nsw i32 %30, %32
  %34 = icmp ult i32 %33, 256
  %35 = icmp sgt i32 %33, -1
  %36 = sext i1 %35 to i8
  %37 = trunc nuw i32 %33 to i8
  %38 = select i1 %34, i8 %37, i8 %36
  store i8 %38, ptr %25, align 1, !tbaa !8
  %39 = load i8, ptr %8, align 1, !tbaa !8
  %40 = zext i8 %39 to i32
  %41 = add nsw i32 %30, %40
  %42 = icmp ult i32 %41, 256
  %43 = icmp sgt i32 %41, -1
  %44 = sext i1 %43 to i8
  %45 = trunc nuw i32 %41 to i8
  %46 = select i1 %42, i8 %45, i8 %44
  %47 = getelementptr inbounds nuw i8, ptr %25, i64 1
  store i8 %46, ptr %47, align 1, !tbaa !8
  %48 = load i8, ptr %9, align 1, !tbaa !8
  %49 = zext i8 %48 to i32
  %50 = add nsw i32 %30, %49
  %51 = icmp ult i32 %50, 256
  %52 = icmp sgt i32 %50, -1
  %53 = sext i1 %52 to i8
  %54 = trunc nuw i32 %50 to i8
  %55 = select i1 %51, i8 %54, i8 %53
  %56 = getelementptr inbounds nuw i8, ptr %25, i64 2
  store i8 %55, ptr %56, align 1, !tbaa !8
  %57 = load i8, ptr %10, align 1, !tbaa !8
  %58 = zext i8 %57 to i32
  %59 = add nsw i32 %30, %58
  %60 = icmp ult i32 %59, 256
  %61 = icmp sgt i32 %59, -1
  %62 = sext i1 %61 to i8
  %63 = trunc nuw i32 %59 to i8
  %64 = select i1 %60, i8 %63, i8 %62
  %65 = getelementptr inbounds nuw i8, ptr %25, i64 3
  store i8 %64, ptr %65, align 1, !tbaa !8
  %66 = load i8, ptr %11, align 1, !tbaa !8
  %67 = zext i8 %66 to i32
  %68 = add nsw i32 %30, %67
  %69 = icmp ult i32 %68, 256
  %70 = icmp sgt i32 %68, -1
  %71 = sext i1 %70 to i8
  %72 = trunc nuw i32 %68 to i8
  %73 = select i1 %69, i8 %72, i8 %71
  %74 = getelementptr inbounds nuw i8, ptr %25, i64 4
  store i8 %73, ptr %74, align 1, !tbaa !8
  %75 = load i8, ptr %12, align 1, !tbaa !8
  %76 = zext i8 %75 to i32
  %77 = add nsw i32 %30, %76
  %78 = icmp ult i32 %77, 256
  %79 = icmp sgt i32 %77, -1
  %80 = sext i1 %79 to i8
  %81 = trunc nuw i32 %77 to i8
  %82 = select i1 %78, i8 %81, i8 %80
  %83 = getelementptr inbounds nuw i8, ptr %25, i64 5
  store i8 %82, ptr %83, align 1, !tbaa !8
  %84 = load i8, ptr %13, align 1, !tbaa !8
  %85 = zext i8 %84 to i32
  %86 = add nsw i32 %30, %85
  %87 = icmp ult i32 %86, 256
  %88 = icmp sgt i32 %86, -1
  %89 = sext i1 %88 to i8
  %90 = trunc nuw i32 %86 to i8
  %91 = select i1 %87, i8 %90, i8 %89
  %92 = getelementptr inbounds nuw i8, ptr %25, i64 6
  store i8 %91, ptr %92, align 1, !tbaa !8
  %93 = load i8, ptr %14, align 1, !tbaa !8
  %94 = zext i8 %93 to i32
  %95 = add nsw i32 %30, %94
  %96 = icmp ult i32 %95, 256
  %97 = icmp sgt i32 %95, -1
  %98 = sext i1 %97 to i8
  %99 = trunc nuw i32 %95 to i8
  %100 = select i1 %96, i8 %99, i8 %98
  %101 = getelementptr inbounds nuw i8, ptr %25, i64 7
  store i8 %100, ptr %101, align 1, !tbaa !8
  %102 = load i8, ptr %15, align 1, !tbaa !8
  %103 = zext i8 %102 to i32
  %104 = add nsw i32 %30, %103
  %105 = icmp ult i32 %104, 256
  %106 = icmp sgt i32 %104, -1
  %107 = sext i1 %106 to i8
  %108 = trunc nuw i32 %104 to i8
  %109 = select i1 %105, i8 %108, i8 %107
  %110 = getelementptr inbounds nuw i8, ptr %25, i64 8
  store i8 %109, ptr %110, align 1, !tbaa !8
  %111 = load i8, ptr %16, align 1, !tbaa !8
  %112 = zext i8 %111 to i32
  %113 = add nsw i32 %30, %112
  %114 = icmp ult i32 %113, 256
  %115 = icmp sgt i32 %113, -1
  %116 = sext i1 %115 to i8
  %117 = trunc nuw i32 %113 to i8
  %118 = select i1 %114, i8 %117, i8 %116
  %119 = getelementptr inbounds nuw i8, ptr %25, i64 9
  store i8 %118, ptr %119, align 1, !tbaa !8
  %120 = load i8, ptr %17, align 1, !tbaa !8
  %121 = zext i8 %120 to i32
  %122 = add nsw i32 %30, %121
  %123 = icmp ult i32 %122, 256
  %124 = icmp sgt i32 %122, -1
  %125 = sext i1 %124 to i8
  %126 = trunc nuw i32 %122 to i8
  %127 = select i1 %123, i8 %126, i8 %125
  %128 = getelementptr inbounds nuw i8, ptr %25, i64 10
  store i8 %127, ptr %128, align 1, !tbaa !8
  %129 = load i8, ptr %18, align 1, !tbaa !8
  %130 = zext i8 %129 to i32
  %131 = add nsw i32 %30, %130
  %132 = icmp ult i32 %131, 256
  %133 = icmp sgt i32 %131, -1
  %134 = sext i1 %133 to i8
  %135 = trunc nuw i32 %131 to i8
  %136 = select i1 %132, i8 %135, i8 %134
  %137 = getelementptr inbounds nuw i8, ptr %25, i64 11
  store i8 %136, ptr %137, align 1, !tbaa !8
  %138 = load i8, ptr %19, align 1, !tbaa !8
  %139 = zext i8 %138 to i32
  %140 = add nsw i32 %30, %139
  %141 = icmp ult i32 %140, 256
  %142 = icmp sgt i32 %140, -1
  %143 = sext i1 %142 to i8
  %144 = trunc nuw i32 %140 to i8
  %145 = select i1 %141, i8 %144, i8 %143
  %146 = getelementptr inbounds nuw i8, ptr %25, i64 12
  store i8 %145, ptr %146, align 1, !tbaa !8
  %147 = load i8, ptr %20, align 1, !tbaa !8
  %148 = zext i8 %147 to i32
  %149 = add nsw i32 %30, %148
  %150 = icmp ult i32 %149, 256
  %151 = icmp sgt i32 %149, -1
  %152 = sext i1 %151 to i8
  %153 = trunc nuw i32 %149 to i8
  %154 = select i1 %150, i8 %153, i8 %152
  %155 = getelementptr inbounds nuw i8, ptr %25, i64 13
  store i8 %154, ptr %155, align 1, !tbaa !8
  %156 = load i8, ptr %21, align 1, !tbaa !8
  %157 = zext i8 %156 to i32
  %158 = add nsw i32 %30, %157
  %159 = icmp ult i32 %158, 256
  %160 = icmp sgt i32 %158, -1
  %161 = sext i1 %160 to i8
  %162 = trunc nuw i32 %158 to i8
  %163 = select i1 %159, i8 %162, i8 %161
  %164 = getelementptr inbounds nuw i8, ptr %25, i64 14
  store i8 %163, ptr %164, align 1, !tbaa !8
  %165 = load i8, ptr %22, align 1, !tbaa !8
  %166 = zext i8 %165 to i32
  %167 = add nsw i32 %30, %166
  %168 = icmp ult i32 %167, 256
  %169 = icmp sgt i32 %167, -1
  %170 = sext i1 %169 to i8
  %171 = trunc nuw i32 %167 to i8
  %172 = select i1 %168, i8 %171, i8 %170
  %173 = getelementptr inbounds nuw i8, ptr %25, i64 15
  store i8 %172, ptr %173, align 1, !tbaa !8
  %174 = getelementptr inbounds i8, ptr %25, i64 %1
  %175 = add nuw nsw i64 %24, 1
  %176 = icmp eq i64 %175, 16
  br i1 %176, label %177, label %23, !llvm.loop !11

177:                                              ; preds = %23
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
