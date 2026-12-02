; ModuleID = '<stdin>'
source_filename = "src/libavcodec/vp9dsp_8bpp.c"
target datalayout = "e-m:e-p270:32:32-p271:32:32-p272:64:64-i64:64-i128:128-f80:128-n8:16:32:64-S128"
target triple = "x86_64-pc-linux-gnu"

; Function Attrs: nofree norecurse nosync nounwind memory(argmem: readwrite) uwtable
define hidden void @tm_32x32_c(ptr noalias noundef writeonly captures(none) %0, i64 noundef %1, ptr noundef readonly captures(none) %2, ptr noundef readonly captures(none) %3) #0 {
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
  %55 = getelementptr inbounds nuw i8, ptr %3, i64 16
  %56 = load i8, ptr %55, align 1, !tbaa !8
  %57 = zext i8 %56 to i32
  %58 = getelementptr inbounds nuw i8, ptr %3, i64 17
  %59 = load i8, ptr %58, align 1, !tbaa !8
  %60 = zext i8 %59 to i32
  %61 = getelementptr inbounds nuw i8, ptr %3, i64 18
  %62 = load i8, ptr %61, align 1, !tbaa !8
  %63 = zext i8 %62 to i32
  %64 = getelementptr inbounds nuw i8, ptr %3, i64 19
  %65 = load i8, ptr %64, align 1, !tbaa !8
  %66 = zext i8 %65 to i32
  %67 = getelementptr inbounds nuw i8, ptr %3, i64 20
  %68 = load i8, ptr %67, align 1, !tbaa !8
  %69 = zext i8 %68 to i32
  %70 = getelementptr inbounds nuw i8, ptr %3, i64 21
  %71 = load i8, ptr %70, align 1, !tbaa !8
  %72 = zext i8 %71 to i32
  %73 = getelementptr inbounds nuw i8, ptr %3, i64 22
  %74 = load i8, ptr %73, align 1, !tbaa !8
  %75 = zext i8 %74 to i32
  %76 = getelementptr inbounds nuw i8, ptr %3, i64 23
  %77 = load i8, ptr %76, align 1, !tbaa !8
  %78 = zext i8 %77 to i32
  %79 = getelementptr inbounds nuw i8, ptr %3, i64 24
  %80 = load i8, ptr %79, align 1, !tbaa !8
  %81 = zext i8 %80 to i32
  %82 = getelementptr inbounds nuw i8, ptr %3, i64 25
  %83 = load i8, ptr %82, align 1, !tbaa !8
  %84 = zext i8 %83 to i32
  %85 = getelementptr inbounds nuw i8, ptr %3, i64 26
  %86 = load i8, ptr %85, align 1, !tbaa !8
  %87 = zext i8 %86 to i32
  %88 = getelementptr inbounds nuw i8, ptr %3, i64 27
  %89 = load i8, ptr %88, align 1, !tbaa !8
  %90 = zext i8 %89 to i32
  %91 = getelementptr inbounds nuw i8, ptr %3, i64 28
  %92 = load i8, ptr %91, align 1, !tbaa !8
  %93 = zext i8 %92 to i32
  %94 = getelementptr inbounds nuw i8, ptr %3, i64 29
  %95 = load i8, ptr %94, align 1, !tbaa !8
  %96 = zext i8 %95 to i32
  %97 = getelementptr inbounds nuw i8, ptr %3, i64 30
  %98 = load i8, ptr %97, align 1, !tbaa !8
  %99 = zext i8 %98 to i32
  %100 = getelementptr inbounds nuw i8, ptr %3, i64 31
  %101 = load i8, ptr %100, align 1, !tbaa !8
  %102 = zext i8 %101 to i32
  br label %103

103:                                              ; preds = %103, %4
  %104 = phi i64 [ 0, %4 ], [ %335, %103 ]
  %105 = phi ptr [ %0, %4 ], [ %334, %103 ]
  %106 = sub nuw nsw i64 31, %104
  %107 = getelementptr inbounds nuw i8, ptr %2, i64 %106
  %108 = load i8, ptr %107, align 1, !tbaa !8
  %109 = zext i8 %108 to i32
  %110 = sub nsw i32 %109, %7
  %111 = add nsw i32 %110, %9
  %112 = icmp ult i32 %111, 256
  %113 = icmp sgt i32 %111, -1
  %114 = sext i1 %113 to i8
  %115 = trunc nuw i32 %111 to i8
  %116 = select i1 %112, i8 %115, i8 %114
  store i8 %116, ptr %105, align 1, !tbaa !8
  %117 = add nsw i32 %110, %12
  %118 = icmp ult i32 %117, 256
  %119 = icmp sgt i32 %117, -1
  %120 = sext i1 %119 to i8
  %121 = trunc nuw i32 %117 to i8
  %122 = select i1 %118, i8 %121, i8 %120
  %123 = getelementptr inbounds nuw i8, ptr %105, i64 1
  store i8 %122, ptr %123, align 1, !tbaa !8
  %124 = add nsw i32 %110, %15
  %125 = icmp ult i32 %124, 256
  %126 = icmp sgt i32 %124, -1
  %127 = sext i1 %126 to i8
  %128 = trunc nuw i32 %124 to i8
  %129 = select i1 %125, i8 %128, i8 %127
  %130 = getelementptr inbounds nuw i8, ptr %105, i64 2
  store i8 %129, ptr %130, align 1, !tbaa !8
  %131 = add nsw i32 %110, %18
  %132 = icmp ult i32 %131, 256
  %133 = icmp sgt i32 %131, -1
  %134 = sext i1 %133 to i8
  %135 = trunc nuw i32 %131 to i8
  %136 = select i1 %132, i8 %135, i8 %134
  %137 = getelementptr inbounds nuw i8, ptr %105, i64 3
  store i8 %136, ptr %137, align 1, !tbaa !8
  %138 = add nsw i32 %110, %21
  %139 = icmp ult i32 %138, 256
  %140 = icmp sgt i32 %138, -1
  %141 = sext i1 %140 to i8
  %142 = trunc nuw i32 %138 to i8
  %143 = select i1 %139, i8 %142, i8 %141
  %144 = getelementptr inbounds nuw i8, ptr %105, i64 4
  store i8 %143, ptr %144, align 1, !tbaa !8
  %145 = add nsw i32 %110, %24
  %146 = icmp ult i32 %145, 256
  %147 = icmp sgt i32 %145, -1
  %148 = sext i1 %147 to i8
  %149 = trunc nuw i32 %145 to i8
  %150 = select i1 %146, i8 %149, i8 %148
  %151 = getelementptr inbounds nuw i8, ptr %105, i64 5
  store i8 %150, ptr %151, align 1, !tbaa !8
  %152 = add nsw i32 %110, %27
  %153 = icmp ult i32 %152, 256
  %154 = icmp sgt i32 %152, -1
  %155 = sext i1 %154 to i8
  %156 = trunc nuw i32 %152 to i8
  %157 = select i1 %153, i8 %156, i8 %155
  %158 = getelementptr inbounds nuw i8, ptr %105, i64 6
  store i8 %157, ptr %158, align 1, !tbaa !8
  %159 = add nsw i32 %110, %30
  %160 = icmp ult i32 %159, 256
  %161 = icmp sgt i32 %159, -1
  %162 = sext i1 %161 to i8
  %163 = trunc nuw i32 %159 to i8
  %164 = select i1 %160, i8 %163, i8 %162
  %165 = getelementptr inbounds nuw i8, ptr %105, i64 7
  store i8 %164, ptr %165, align 1, !tbaa !8
  %166 = add nsw i32 %110, %33
  %167 = icmp ult i32 %166, 256
  %168 = icmp sgt i32 %166, -1
  %169 = sext i1 %168 to i8
  %170 = trunc nuw i32 %166 to i8
  %171 = select i1 %167, i8 %170, i8 %169
  %172 = getelementptr inbounds nuw i8, ptr %105, i64 8
  store i8 %171, ptr %172, align 1, !tbaa !8
  %173 = add nsw i32 %110, %36
  %174 = icmp ult i32 %173, 256
  %175 = icmp sgt i32 %173, -1
  %176 = sext i1 %175 to i8
  %177 = trunc nuw i32 %173 to i8
  %178 = select i1 %174, i8 %177, i8 %176
  %179 = getelementptr inbounds nuw i8, ptr %105, i64 9
  store i8 %178, ptr %179, align 1, !tbaa !8
  %180 = add nsw i32 %110, %39
  %181 = icmp ult i32 %180, 256
  %182 = icmp sgt i32 %180, -1
  %183 = sext i1 %182 to i8
  %184 = trunc nuw i32 %180 to i8
  %185 = select i1 %181, i8 %184, i8 %183
  %186 = getelementptr inbounds nuw i8, ptr %105, i64 10
  store i8 %185, ptr %186, align 1, !tbaa !8
  %187 = add nsw i32 %110, %42
  %188 = icmp ult i32 %187, 256
  %189 = icmp sgt i32 %187, -1
  %190 = sext i1 %189 to i8
  %191 = trunc nuw i32 %187 to i8
  %192 = select i1 %188, i8 %191, i8 %190
  %193 = getelementptr inbounds nuw i8, ptr %105, i64 11
  store i8 %192, ptr %193, align 1, !tbaa !8
  %194 = add nsw i32 %110, %45
  %195 = icmp ult i32 %194, 256
  %196 = icmp sgt i32 %194, -1
  %197 = sext i1 %196 to i8
  %198 = trunc nuw i32 %194 to i8
  %199 = select i1 %195, i8 %198, i8 %197
  %200 = getelementptr inbounds nuw i8, ptr %105, i64 12
  store i8 %199, ptr %200, align 1, !tbaa !8
  %201 = add nsw i32 %110, %48
  %202 = icmp ult i32 %201, 256
  %203 = icmp sgt i32 %201, -1
  %204 = sext i1 %203 to i8
  %205 = trunc nuw i32 %201 to i8
  %206 = select i1 %202, i8 %205, i8 %204
  %207 = getelementptr inbounds nuw i8, ptr %105, i64 13
  store i8 %206, ptr %207, align 1, !tbaa !8
  %208 = add nsw i32 %110, %51
  %209 = icmp ult i32 %208, 256
  %210 = icmp sgt i32 %208, -1
  %211 = sext i1 %210 to i8
  %212 = trunc nuw i32 %208 to i8
  %213 = select i1 %209, i8 %212, i8 %211
  %214 = getelementptr inbounds nuw i8, ptr %105, i64 14
  store i8 %213, ptr %214, align 1, !tbaa !8
  %215 = add nsw i32 %110, %54
  %216 = icmp ult i32 %215, 256
  %217 = icmp sgt i32 %215, -1
  %218 = sext i1 %217 to i8
  %219 = trunc nuw i32 %215 to i8
  %220 = select i1 %216, i8 %219, i8 %218
  %221 = getelementptr inbounds nuw i8, ptr %105, i64 15
  store i8 %220, ptr %221, align 1, !tbaa !8
  %222 = add nsw i32 %110, %57
  %223 = icmp ult i32 %222, 256
  %224 = icmp sgt i32 %222, -1
  %225 = sext i1 %224 to i8
  %226 = trunc nuw i32 %222 to i8
  %227 = select i1 %223, i8 %226, i8 %225
  %228 = getelementptr inbounds nuw i8, ptr %105, i64 16
  store i8 %227, ptr %228, align 1, !tbaa !8
  %229 = add nsw i32 %110, %60
  %230 = icmp ult i32 %229, 256
  %231 = icmp sgt i32 %229, -1
  %232 = sext i1 %231 to i8
  %233 = trunc nuw i32 %229 to i8
  %234 = select i1 %230, i8 %233, i8 %232
  %235 = getelementptr inbounds nuw i8, ptr %105, i64 17
  store i8 %234, ptr %235, align 1, !tbaa !8
  %236 = add nsw i32 %110, %63
  %237 = icmp ult i32 %236, 256
  %238 = icmp sgt i32 %236, -1
  %239 = sext i1 %238 to i8
  %240 = trunc nuw i32 %236 to i8
  %241 = select i1 %237, i8 %240, i8 %239
  %242 = getelementptr inbounds nuw i8, ptr %105, i64 18
  store i8 %241, ptr %242, align 1, !tbaa !8
  %243 = add nsw i32 %110, %66
  %244 = icmp ult i32 %243, 256
  %245 = icmp sgt i32 %243, -1
  %246 = sext i1 %245 to i8
  %247 = trunc nuw i32 %243 to i8
  %248 = select i1 %244, i8 %247, i8 %246
  %249 = getelementptr inbounds nuw i8, ptr %105, i64 19
  store i8 %248, ptr %249, align 1, !tbaa !8
  %250 = add nsw i32 %110, %69
  %251 = icmp ult i32 %250, 256
  %252 = icmp sgt i32 %250, -1
  %253 = sext i1 %252 to i8
  %254 = trunc nuw i32 %250 to i8
  %255 = select i1 %251, i8 %254, i8 %253
  %256 = getelementptr inbounds nuw i8, ptr %105, i64 20
  store i8 %255, ptr %256, align 1, !tbaa !8
  %257 = add nsw i32 %110, %72
  %258 = icmp ult i32 %257, 256
  %259 = icmp sgt i32 %257, -1
  %260 = sext i1 %259 to i8
  %261 = trunc nuw i32 %257 to i8
  %262 = select i1 %258, i8 %261, i8 %260
  %263 = getelementptr inbounds nuw i8, ptr %105, i64 21
  store i8 %262, ptr %263, align 1, !tbaa !8
  %264 = add nsw i32 %110, %75
  %265 = icmp ult i32 %264, 256
  %266 = icmp sgt i32 %264, -1
  %267 = sext i1 %266 to i8
  %268 = trunc nuw i32 %264 to i8
  %269 = select i1 %265, i8 %268, i8 %267
  %270 = getelementptr inbounds nuw i8, ptr %105, i64 22
  store i8 %269, ptr %270, align 1, !tbaa !8
  %271 = add nsw i32 %110, %78
  %272 = icmp ult i32 %271, 256
  %273 = icmp sgt i32 %271, -1
  %274 = sext i1 %273 to i8
  %275 = trunc nuw i32 %271 to i8
  %276 = select i1 %272, i8 %275, i8 %274
  %277 = getelementptr inbounds nuw i8, ptr %105, i64 23
  store i8 %276, ptr %277, align 1, !tbaa !8
  %278 = add nsw i32 %110, %81
  %279 = icmp ult i32 %278, 256
  %280 = icmp sgt i32 %278, -1
  %281 = sext i1 %280 to i8
  %282 = trunc nuw i32 %278 to i8
  %283 = select i1 %279, i8 %282, i8 %281
  %284 = getelementptr inbounds nuw i8, ptr %105, i64 24
  store i8 %283, ptr %284, align 1, !tbaa !8
  %285 = add nsw i32 %110, %84
  %286 = icmp ult i32 %285, 256
  %287 = icmp sgt i32 %285, -1
  %288 = sext i1 %287 to i8
  %289 = trunc nuw i32 %285 to i8
  %290 = select i1 %286, i8 %289, i8 %288
  %291 = getelementptr inbounds nuw i8, ptr %105, i64 25
  store i8 %290, ptr %291, align 1, !tbaa !8
  %292 = add nsw i32 %110, %87
  %293 = icmp ult i32 %292, 256
  %294 = icmp sgt i32 %292, -1
  %295 = sext i1 %294 to i8
  %296 = trunc nuw i32 %292 to i8
  %297 = select i1 %293, i8 %296, i8 %295
  %298 = getelementptr inbounds nuw i8, ptr %105, i64 26
  store i8 %297, ptr %298, align 1, !tbaa !8
  %299 = add nsw i32 %110, %90
  %300 = icmp ult i32 %299, 256
  %301 = icmp sgt i32 %299, -1
  %302 = sext i1 %301 to i8
  %303 = trunc nuw i32 %299 to i8
  %304 = select i1 %300, i8 %303, i8 %302
  %305 = getelementptr inbounds nuw i8, ptr %105, i64 27
  store i8 %304, ptr %305, align 1, !tbaa !8
  %306 = add nsw i32 %110, %93
  %307 = icmp ult i32 %306, 256
  %308 = icmp sgt i32 %306, -1
  %309 = sext i1 %308 to i8
  %310 = trunc nuw i32 %306 to i8
  %311 = select i1 %307, i8 %310, i8 %309
  %312 = getelementptr inbounds nuw i8, ptr %105, i64 28
  store i8 %311, ptr %312, align 1, !tbaa !8
  %313 = add nsw i32 %110, %96
  %314 = icmp ult i32 %313, 256
  %315 = icmp sgt i32 %313, -1
  %316 = sext i1 %315 to i8
  %317 = trunc nuw i32 %313 to i8
  %318 = select i1 %314, i8 %317, i8 %316
  %319 = getelementptr inbounds nuw i8, ptr %105, i64 29
  store i8 %318, ptr %319, align 1, !tbaa !8
  %320 = add nsw i32 %110, %99
  %321 = icmp ult i32 %320, 256
  %322 = icmp sgt i32 %320, -1
  %323 = sext i1 %322 to i8
  %324 = trunc nuw i32 %320 to i8
  %325 = select i1 %321, i8 %324, i8 %323
  %326 = getelementptr inbounds nuw i8, ptr %105, i64 30
  store i8 %325, ptr %326, align 1, !tbaa !8
  %327 = add nsw i32 %110, %102
  %328 = icmp ult i32 %327, 256
  %329 = icmp sgt i32 %327, -1
  %330 = sext i1 %329 to i8
  %331 = trunc nuw i32 %327 to i8
  %332 = select i1 %328, i8 %331, i8 %330
  %333 = getelementptr inbounds nuw i8, ptr %105, i64 31
  store i8 %332, ptr %333, align 1, !tbaa !8
  %334 = getelementptr inbounds i8, ptr %105, i64 %1
  %335 = add nuw nsw i64 %104, 1
  %336 = icmp eq i64 %335, 32
  br i1 %336, label %337, label %103, !llvm.loop !11

337:                                              ; preds = %103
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
