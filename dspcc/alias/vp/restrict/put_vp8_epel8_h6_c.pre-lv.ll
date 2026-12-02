; ModuleID = '<stdin>'
source_filename = "src/libavcodec/vp8dsp.c"
target datalayout = "e-m:e-p270:32:32-p271:32:32-p272:64:64-i64:64-i128:128-f80:128-n8:16:32:64-S128"
target triple = "x86_64-pc-linux-gnu"

@subpel_filters = external hidden unnamed_addr constant [7 x [6 x i8]], align 16
@ff_crop_tab = external hidden local_unnamed_addr constant [2304 x i8], align 16

; Function Attrs: nofree norecurse nosync nounwind memory(argmem: readwrite) uwtable
define hidden void @put_vp8_epel8_h6_c(ptr noalias noundef writeonly captures(none) %0, i64 noundef %1, ptr noundef readonly captures(none) %2, i64 noundef %3, i32 noundef %4, i32 noundef %5, i32 %6) #0 {
  %8 = icmp sgt i32 %4, 0
  br i1 %8, label %9, label %221

9:                                                ; preds = %7
  %10 = add nsw i32 %5, -1
  %11 = sext i32 %10 to i64
  %12 = getelementptr inbounds [7 x [6 x i8]], ptr @subpel_filters, i64 0, i64 %11
  %13 = getelementptr inbounds nuw i8, ptr %12, i64 2
  %14 = load i8, ptr %13, align 1, !tbaa !8
  %15 = zext i8 %14 to i32
  %16 = getelementptr inbounds nuw i8, ptr %12, i64 1
  %17 = load i8, ptr %16, align 1, !tbaa !8
  %18 = zext i8 %17 to i32
  %19 = load i8, ptr %12, align 1, !tbaa !8
  %20 = zext i8 %19 to i32
  %21 = getelementptr inbounds nuw i8, ptr %12, i64 3
  %22 = load i8, ptr %21, align 1, !tbaa !8
  %23 = zext i8 %22 to i32
  %24 = getelementptr inbounds nuw i8, ptr %12, i64 4
  %25 = load i8, ptr %24, align 1, !tbaa !8
  %26 = zext i8 %25 to i32
  %27 = getelementptr inbounds nuw i8, ptr %12, i64 5
  %28 = load i8, ptr %27, align 1, !tbaa !8
  %29 = zext i8 %28 to i32
  br label %30

30:                                               ; preds = %30, %9
  %31 = phi i32 [ 0, %9 ], [ %218, %30 ]
  %32 = phi ptr [ %0, %9 ], [ %216, %30 ]
  %33 = phi ptr [ %2, %9 ], [ %217, %30 ]
  %34 = load i8, ptr %33, align 1, !tbaa !8
  %35 = zext i8 %34 to i32
  %36 = mul nuw nsw i32 %35, %15
  %37 = getelementptr i8, ptr %33, i64 -1
  %38 = load i8, ptr %37, align 1, !tbaa !8
  %39 = zext i8 %38 to i32
  %40 = mul nuw nsw i32 %18, %39
  %41 = getelementptr i8, ptr %33, i64 -2
  %42 = load i8, ptr %41, align 1, !tbaa !8
  %43 = zext i8 %42 to i32
  %44 = mul nuw nsw i32 %43, %20
  %45 = getelementptr inbounds nuw i8, ptr %33, i64 1
  %46 = load i8, ptr %45, align 1, !tbaa !8
  %47 = zext i8 %46 to i32
  %48 = mul nuw nsw i32 %47, %23
  %49 = getelementptr inbounds nuw i8, ptr %33, i64 2
  %50 = load i8, ptr %49, align 1, !tbaa !8
  %51 = zext i8 %50 to i32
  %52 = mul nuw nsw i32 %26, %51
  %53 = getelementptr inbounds nuw i8, ptr %33, i64 3
  %54 = load i8, ptr %53, align 1, !tbaa !8
  %55 = zext i8 %54 to i32
  %56 = mul nuw nsw i32 %55, %29
  %57 = add nuw nsw i32 %52, %40
  %58 = add nuw nsw i32 %36, 64
  %59 = add nuw nsw i32 %58, %44
  %60 = add nuw nsw i32 %59, %48
  %61 = add nuw nsw i32 %60, %56
  %62 = sub nsw i32 %61, %57
  %63 = ashr i32 %62, 7
  %64 = sext i32 %63 to i64
  %65 = getelementptr inbounds i8, ptr getelementptr inbounds nuw (i8, ptr @ff_crop_tab, i64 1024), i64 %64
  %66 = load i8, ptr %65, align 1, !tbaa !8
  store i8 %66, ptr %32, align 1, !tbaa !8
  %67 = mul nuw nsw i32 %47, %15
  %68 = mul nuw nsw i32 %18, %35
  %69 = mul nuw nsw i32 %39, %20
  %70 = mul nuw nsw i32 %51, %23
  %71 = mul nuw nsw i32 %26, %55
  %72 = getelementptr inbounds nuw i8, ptr %33, i64 4
  %73 = load i8, ptr %72, align 1, !tbaa !8
  %74 = zext i8 %73 to i32
  %75 = mul nuw nsw i32 %74, %29
  %76 = add nuw nsw i32 %71, %68
  %77 = add nuw nsw i32 %67, 64
  %78 = add nuw nsw i32 %77, %69
  %79 = add nuw nsw i32 %78, %70
  %80 = add nuw nsw i32 %79, %75
  %81 = sub nsw i32 %80, %76
  %82 = ashr i32 %81, 7
  %83 = sext i32 %82 to i64
  %84 = getelementptr inbounds i8, ptr getelementptr inbounds nuw (i8, ptr @ff_crop_tab, i64 1024), i64 %83
  %85 = load i8, ptr %84, align 1, !tbaa !8
  %86 = getelementptr inbounds nuw i8, ptr %32, i64 1
  store i8 %85, ptr %86, align 1, !tbaa !8
  %87 = mul nuw nsw i32 %51, %15
  %88 = mul nuw nsw i32 %18, %47
  %89 = mul nuw nsw i32 %35, %20
  %90 = mul nuw nsw i32 %55, %23
  %91 = mul nuw nsw i32 %26, %74
  %92 = getelementptr inbounds nuw i8, ptr %33, i64 5
  %93 = load i8, ptr %92, align 1, !tbaa !8
  %94 = zext i8 %93 to i32
  %95 = mul nuw nsw i32 %94, %29
  %96 = add nuw nsw i32 %91, %88
  %97 = add nuw nsw i32 %87, 64
  %98 = add nuw nsw i32 %97, %89
  %99 = add nuw nsw i32 %98, %90
  %100 = add nuw nsw i32 %99, %95
  %101 = sub nsw i32 %100, %96
  %102 = ashr i32 %101, 7
  %103 = sext i32 %102 to i64
  %104 = getelementptr inbounds i8, ptr getelementptr inbounds nuw (i8, ptr @ff_crop_tab, i64 1024), i64 %103
  %105 = load i8, ptr %104, align 1, !tbaa !8
  %106 = getelementptr inbounds nuw i8, ptr %32, i64 2
  store i8 %105, ptr %106, align 1, !tbaa !8
  %107 = mul nuw nsw i32 %55, %15
  %108 = mul nuw nsw i32 %18, %51
  %109 = mul nuw nsw i32 %47, %20
  %110 = mul nuw nsw i32 %74, %23
  %111 = mul nuw nsw i32 %26, %94
  %112 = getelementptr inbounds nuw i8, ptr %33, i64 6
  %113 = load i8, ptr %112, align 1, !tbaa !8
  %114 = zext i8 %113 to i32
  %115 = mul nuw nsw i32 %114, %29
  %116 = add nuw nsw i32 %111, %108
  %117 = add nuw nsw i32 %107, 64
  %118 = add nuw nsw i32 %117, %109
  %119 = add nuw nsw i32 %118, %110
  %120 = add nuw nsw i32 %119, %115
  %121 = sub nsw i32 %120, %116
  %122 = ashr i32 %121, 7
  %123 = sext i32 %122 to i64
  %124 = getelementptr inbounds i8, ptr getelementptr inbounds nuw (i8, ptr @ff_crop_tab, i64 1024), i64 %123
  %125 = load i8, ptr %124, align 1, !tbaa !8
  %126 = getelementptr inbounds nuw i8, ptr %32, i64 3
  store i8 %125, ptr %126, align 1, !tbaa !8
  %127 = mul nuw nsw i32 %74, %15
  %128 = mul nuw nsw i32 %18, %55
  %129 = mul nuw nsw i32 %51, %20
  %130 = mul nuw nsw i32 %94, %23
  %131 = mul nuw nsw i32 %26, %114
  %132 = getelementptr inbounds nuw i8, ptr %33, i64 7
  %133 = load i8, ptr %132, align 1, !tbaa !8
  %134 = zext i8 %133 to i32
  %135 = mul nuw nsw i32 %134, %29
  %136 = add nuw nsw i32 %131, %128
  %137 = add nuw nsw i32 %127, 64
  %138 = add nuw nsw i32 %137, %129
  %139 = add nuw nsw i32 %138, %130
  %140 = add nuw nsw i32 %139, %135
  %141 = sub nsw i32 %140, %136
  %142 = ashr i32 %141, 7
  %143 = sext i32 %142 to i64
  %144 = getelementptr inbounds i8, ptr getelementptr inbounds nuw (i8, ptr @ff_crop_tab, i64 1024), i64 %143
  %145 = load i8, ptr %144, align 1, !tbaa !8
  %146 = getelementptr inbounds nuw i8, ptr %32, i64 4
  store i8 %145, ptr %146, align 1, !tbaa !8
  %147 = mul nuw nsw i32 %94, %15
  %148 = mul nuw nsw i32 %18, %74
  %149 = getelementptr i8, ptr %33, i64 3
  %150 = load i8, ptr %149, align 1, !tbaa !8
  %151 = zext i8 %150 to i32
  %152 = mul nuw nsw i32 %151, %20
  %153 = mul nuw nsw i32 %114, %23
  %154 = mul nuw nsw i32 %26, %134
  %155 = getelementptr inbounds nuw i8, ptr %33, i64 8
  %156 = load i8, ptr %155, align 1, !tbaa !8
  %157 = zext i8 %156 to i32
  %158 = mul nuw nsw i32 %157, %29
  %159 = add nuw nsw i32 %154, %148
  %160 = add nuw nsw i32 %147, 64
  %161 = add nuw nsw i32 %160, %152
  %162 = add nuw nsw i32 %161, %153
  %163 = add nuw nsw i32 %162, %158
  %164 = sub nsw i32 %163, %159
  %165 = ashr i32 %164, 7
  %166 = sext i32 %165 to i64
  %167 = getelementptr inbounds i8, ptr getelementptr inbounds nuw (i8, ptr @ff_crop_tab, i64 1024), i64 %166
  %168 = load i8, ptr %167, align 1, !tbaa !8
  %169 = getelementptr inbounds nuw i8, ptr %32, i64 5
  store i8 %168, ptr %169, align 1, !tbaa !8
  %170 = mul nuw nsw i32 %114, %15
  %171 = mul nuw nsw i32 %18, %94
  %172 = getelementptr i8, ptr %33, i64 4
  %173 = load i8, ptr %172, align 1, !tbaa !8
  %174 = zext i8 %173 to i32
  %175 = mul nuw nsw i32 %174, %20
  %176 = mul nuw nsw i32 %134, %23
  %177 = mul nuw nsw i32 %26, %157
  %178 = getelementptr inbounds nuw i8, ptr %33, i64 9
  %179 = load i8, ptr %178, align 1, !tbaa !8
  %180 = zext i8 %179 to i32
  %181 = mul nuw nsw i32 %180, %29
  %182 = add nuw nsw i32 %177, %171
  %183 = add nuw nsw i32 %170, 64
  %184 = add nuw nsw i32 %183, %175
  %185 = add nuw nsw i32 %184, %176
  %186 = add nuw nsw i32 %185, %181
  %187 = sub nsw i32 %186, %182
  %188 = ashr i32 %187, 7
  %189 = sext i32 %188 to i64
  %190 = getelementptr inbounds i8, ptr getelementptr inbounds nuw (i8, ptr @ff_crop_tab, i64 1024), i64 %189
  %191 = load i8, ptr %190, align 1, !tbaa !8
  %192 = getelementptr inbounds nuw i8, ptr %32, i64 6
  store i8 %191, ptr %192, align 1, !tbaa !8
  %193 = mul nuw nsw i32 %134, %15
  %194 = mul nuw nsw i32 %18, %114
  %195 = getelementptr i8, ptr %33, i64 5
  %196 = load i8, ptr %195, align 1, !tbaa !8
  %197 = zext i8 %196 to i32
  %198 = mul nuw nsw i32 %197, %20
  %199 = mul nuw nsw i32 %157, %23
  %200 = mul nuw nsw i32 %26, %180
  %201 = getelementptr inbounds nuw i8, ptr %33, i64 10
  %202 = load i8, ptr %201, align 1, !tbaa !8
  %203 = zext i8 %202 to i32
  %204 = mul nuw nsw i32 %203, %29
  %205 = add nuw nsw i32 %200, %194
  %206 = add nuw nsw i32 %193, 64
  %207 = add nuw nsw i32 %206, %198
  %208 = add nuw nsw i32 %207, %199
  %209 = add nuw nsw i32 %208, %204
  %210 = sub nsw i32 %209, %205
  %211 = ashr i32 %210, 7
  %212 = sext i32 %211 to i64
  %213 = getelementptr inbounds i8, ptr getelementptr inbounds nuw (i8, ptr @ff_crop_tab, i64 1024), i64 %212
  %214 = load i8, ptr %213, align 1, !tbaa !8
  %215 = getelementptr inbounds nuw i8, ptr %32, i64 7
  store i8 %214, ptr %215, align 1, !tbaa !8
  %216 = getelementptr inbounds i8, ptr %32, i64 %1
  %217 = getelementptr inbounds i8, ptr %33, i64 %3
  %218 = add nuw nsw i32 %31, 1
  %219 = icmp eq i32 %218, %4
  br i1 %219, label %220, label %30, !llvm.loop !11

220:                                              ; preds = %30
  br label %221

221:                                              ; preds = %220, %7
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
