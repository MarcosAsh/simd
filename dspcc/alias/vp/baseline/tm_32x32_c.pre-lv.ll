; ModuleID = '<stdin>'
source_filename = "src/libavcodec/vp9dsp_8bpp.c"
target datalayout = "e-m:e-p270:32:32-p271:32:32-p272:64:64-i64:64-i128:128-f80:128-n8:16:32:64-S128"
target triple = "x86_64-pc-linux-gnu"

; Function Attrs: nofree norecurse nosync nounwind memory(argmem: readwrite) uwtable
define hidden void @tm_32x32_c(ptr noundef writeonly captures(none) %0, i64 noundef %1, ptr noundef readonly captures(none) %2, ptr noundef readonly captures(none) %3) #0 {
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
  %23 = getelementptr inbounds nuw i8, ptr %3, i64 16
  %24 = getelementptr inbounds nuw i8, ptr %3, i64 17
  %25 = getelementptr inbounds nuw i8, ptr %3, i64 18
  %26 = getelementptr inbounds nuw i8, ptr %3, i64 19
  %27 = getelementptr inbounds nuw i8, ptr %3, i64 20
  %28 = getelementptr inbounds nuw i8, ptr %3, i64 21
  %29 = getelementptr inbounds nuw i8, ptr %3, i64 22
  %30 = getelementptr inbounds nuw i8, ptr %3, i64 23
  %31 = getelementptr inbounds nuw i8, ptr %3, i64 24
  %32 = getelementptr inbounds nuw i8, ptr %3, i64 25
  %33 = getelementptr inbounds nuw i8, ptr %3, i64 26
  %34 = getelementptr inbounds nuw i8, ptr %3, i64 27
  %35 = getelementptr inbounds nuw i8, ptr %3, i64 28
  %36 = getelementptr inbounds nuw i8, ptr %3, i64 29
  %37 = getelementptr inbounds nuw i8, ptr %3, i64 30
  %38 = getelementptr inbounds nuw i8, ptr %3, i64 31
  br label %39

39:                                               ; preds = %39, %4
  %40 = phi i64 [ 0, %4 ], [ %335, %39 ]
  %41 = phi ptr [ %0, %4 ], [ %334, %39 ]
  %42 = sub nuw nsw i64 31, %40
  %43 = getelementptr inbounds nuw i8, ptr %2, i64 %42
  %44 = load i8, ptr %43, align 1, !tbaa !8
  %45 = zext i8 %44 to i32
  %46 = sub nsw i32 %45, %7
  %47 = load i8, ptr %3, align 1, !tbaa !8
  %48 = zext i8 %47 to i32
  %49 = add nsw i32 %46, %48
  %50 = icmp ult i32 %49, 256
  %51 = icmp sgt i32 %49, -1
  %52 = sext i1 %51 to i8
  %53 = trunc nuw i32 %49 to i8
  %54 = select i1 %50, i8 %53, i8 %52
  store i8 %54, ptr %41, align 1, !tbaa !8
  %55 = load i8, ptr %8, align 1, !tbaa !8
  %56 = zext i8 %55 to i32
  %57 = add nsw i32 %46, %56
  %58 = icmp ult i32 %57, 256
  %59 = icmp sgt i32 %57, -1
  %60 = sext i1 %59 to i8
  %61 = trunc nuw i32 %57 to i8
  %62 = select i1 %58, i8 %61, i8 %60
  %63 = getelementptr inbounds nuw i8, ptr %41, i64 1
  store i8 %62, ptr %63, align 1, !tbaa !8
  %64 = load i8, ptr %9, align 1, !tbaa !8
  %65 = zext i8 %64 to i32
  %66 = add nsw i32 %46, %65
  %67 = icmp ult i32 %66, 256
  %68 = icmp sgt i32 %66, -1
  %69 = sext i1 %68 to i8
  %70 = trunc nuw i32 %66 to i8
  %71 = select i1 %67, i8 %70, i8 %69
  %72 = getelementptr inbounds nuw i8, ptr %41, i64 2
  store i8 %71, ptr %72, align 1, !tbaa !8
  %73 = load i8, ptr %10, align 1, !tbaa !8
  %74 = zext i8 %73 to i32
  %75 = add nsw i32 %46, %74
  %76 = icmp ult i32 %75, 256
  %77 = icmp sgt i32 %75, -1
  %78 = sext i1 %77 to i8
  %79 = trunc nuw i32 %75 to i8
  %80 = select i1 %76, i8 %79, i8 %78
  %81 = getelementptr inbounds nuw i8, ptr %41, i64 3
  store i8 %80, ptr %81, align 1, !tbaa !8
  %82 = load i8, ptr %11, align 1, !tbaa !8
  %83 = zext i8 %82 to i32
  %84 = add nsw i32 %46, %83
  %85 = icmp ult i32 %84, 256
  %86 = icmp sgt i32 %84, -1
  %87 = sext i1 %86 to i8
  %88 = trunc nuw i32 %84 to i8
  %89 = select i1 %85, i8 %88, i8 %87
  %90 = getelementptr inbounds nuw i8, ptr %41, i64 4
  store i8 %89, ptr %90, align 1, !tbaa !8
  %91 = load i8, ptr %12, align 1, !tbaa !8
  %92 = zext i8 %91 to i32
  %93 = add nsw i32 %46, %92
  %94 = icmp ult i32 %93, 256
  %95 = icmp sgt i32 %93, -1
  %96 = sext i1 %95 to i8
  %97 = trunc nuw i32 %93 to i8
  %98 = select i1 %94, i8 %97, i8 %96
  %99 = getelementptr inbounds nuw i8, ptr %41, i64 5
  store i8 %98, ptr %99, align 1, !tbaa !8
  %100 = load i8, ptr %13, align 1, !tbaa !8
  %101 = zext i8 %100 to i32
  %102 = add nsw i32 %46, %101
  %103 = icmp ult i32 %102, 256
  %104 = icmp sgt i32 %102, -1
  %105 = sext i1 %104 to i8
  %106 = trunc nuw i32 %102 to i8
  %107 = select i1 %103, i8 %106, i8 %105
  %108 = getelementptr inbounds nuw i8, ptr %41, i64 6
  store i8 %107, ptr %108, align 1, !tbaa !8
  %109 = load i8, ptr %14, align 1, !tbaa !8
  %110 = zext i8 %109 to i32
  %111 = add nsw i32 %46, %110
  %112 = icmp ult i32 %111, 256
  %113 = icmp sgt i32 %111, -1
  %114 = sext i1 %113 to i8
  %115 = trunc nuw i32 %111 to i8
  %116 = select i1 %112, i8 %115, i8 %114
  %117 = getelementptr inbounds nuw i8, ptr %41, i64 7
  store i8 %116, ptr %117, align 1, !tbaa !8
  %118 = load i8, ptr %15, align 1, !tbaa !8
  %119 = zext i8 %118 to i32
  %120 = add nsw i32 %46, %119
  %121 = icmp ult i32 %120, 256
  %122 = icmp sgt i32 %120, -1
  %123 = sext i1 %122 to i8
  %124 = trunc nuw i32 %120 to i8
  %125 = select i1 %121, i8 %124, i8 %123
  %126 = getelementptr inbounds nuw i8, ptr %41, i64 8
  store i8 %125, ptr %126, align 1, !tbaa !8
  %127 = load i8, ptr %16, align 1, !tbaa !8
  %128 = zext i8 %127 to i32
  %129 = add nsw i32 %46, %128
  %130 = icmp ult i32 %129, 256
  %131 = icmp sgt i32 %129, -1
  %132 = sext i1 %131 to i8
  %133 = trunc nuw i32 %129 to i8
  %134 = select i1 %130, i8 %133, i8 %132
  %135 = getelementptr inbounds nuw i8, ptr %41, i64 9
  store i8 %134, ptr %135, align 1, !tbaa !8
  %136 = load i8, ptr %17, align 1, !tbaa !8
  %137 = zext i8 %136 to i32
  %138 = add nsw i32 %46, %137
  %139 = icmp ult i32 %138, 256
  %140 = icmp sgt i32 %138, -1
  %141 = sext i1 %140 to i8
  %142 = trunc nuw i32 %138 to i8
  %143 = select i1 %139, i8 %142, i8 %141
  %144 = getelementptr inbounds nuw i8, ptr %41, i64 10
  store i8 %143, ptr %144, align 1, !tbaa !8
  %145 = load i8, ptr %18, align 1, !tbaa !8
  %146 = zext i8 %145 to i32
  %147 = add nsw i32 %46, %146
  %148 = icmp ult i32 %147, 256
  %149 = icmp sgt i32 %147, -1
  %150 = sext i1 %149 to i8
  %151 = trunc nuw i32 %147 to i8
  %152 = select i1 %148, i8 %151, i8 %150
  %153 = getelementptr inbounds nuw i8, ptr %41, i64 11
  store i8 %152, ptr %153, align 1, !tbaa !8
  %154 = load i8, ptr %19, align 1, !tbaa !8
  %155 = zext i8 %154 to i32
  %156 = add nsw i32 %46, %155
  %157 = icmp ult i32 %156, 256
  %158 = icmp sgt i32 %156, -1
  %159 = sext i1 %158 to i8
  %160 = trunc nuw i32 %156 to i8
  %161 = select i1 %157, i8 %160, i8 %159
  %162 = getelementptr inbounds nuw i8, ptr %41, i64 12
  store i8 %161, ptr %162, align 1, !tbaa !8
  %163 = load i8, ptr %20, align 1, !tbaa !8
  %164 = zext i8 %163 to i32
  %165 = add nsw i32 %46, %164
  %166 = icmp ult i32 %165, 256
  %167 = icmp sgt i32 %165, -1
  %168 = sext i1 %167 to i8
  %169 = trunc nuw i32 %165 to i8
  %170 = select i1 %166, i8 %169, i8 %168
  %171 = getelementptr inbounds nuw i8, ptr %41, i64 13
  store i8 %170, ptr %171, align 1, !tbaa !8
  %172 = load i8, ptr %21, align 1, !tbaa !8
  %173 = zext i8 %172 to i32
  %174 = add nsw i32 %46, %173
  %175 = icmp ult i32 %174, 256
  %176 = icmp sgt i32 %174, -1
  %177 = sext i1 %176 to i8
  %178 = trunc nuw i32 %174 to i8
  %179 = select i1 %175, i8 %178, i8 %177
  %180 = getelementptr inbounds nuw i8, ptr %41, i64 14
  store i8 %179, ptr %180, align 1, !tbaa !8
  %181 = load i8, ptr %22, align 1, !tbaa !8
  %182 = zext i8 %181 to i32
  %183 = add nsw i32 %46, %182
  %184 = icmp ult i32 %183, 256
  %185 = icmp sgt i32 %183, -1
  %186 = sext i1 %185 to i8
  %187 = trunc nuw i32 %183 to i8
  %188 = select i1 %184, i8 %187, i8 %186
  %189 = getelementptr inbounds nuw i8, ptr %41, i64 15
  store i8 %188, ptr %189, align 1, !tbaa !8
  %190 = load i8, ptr %23, align 1, !tbaa !8
  %191 = zext i8 %190 to i32
  %192 = add nsw i32 %46, %191
  %193 = icmp ult i32 %192, 256
  %194 = icmp sgt i32 %192, -1
  %195 = sext i1 %194 to i8
  %196 = trunc nuw i32 %192 to i8
  %197 = select i1 %193, i8 %196, i8 %195
  %198 = getelementptr inbounds nuw i8, ptr %41, i64 16
  store i8 %197, ptr %198, align 1, !tbaa !8
  %199 = load i8, ptr %24, align 1, !tbaa !8
  %200 = zext i8 %199 to i32
  %201 = add nsw i32 %46, %200
  %202 = icmp ult i32 %201, 256
  %203 = icmp sgt i32 %201, -1
  %204 = sext i1 %203 to i8
  %205 = trunc nuw i32 %201 to i8
  %206 = select i1 %202, i8 %205, i8 %204
  %207 = getelementptr inbounds nuw i8, ptr %41, i64 17
  store i8 %206, ptr %207, align 1, !tbaa !8
  %208 = load i8, ptr %25, align 1, !tbaa !8
  %209 = zext i8 %208 to i32
  %210 = add nsw i32 %46, %209
  %211 = icmp ult i32 %210, 256
  %212 = icmp sgt i32 %210, -1
  %213 = sext i1 %212 to i8
  %214 = trunc nuw i32 %210 to i8
  %215 = select i1 %211, i8 %214, i8 %213
  %216 = getelementptr inbounds nuw i8, ptr %41, i64 18
  store i8 %215, ptr %216, align 1, !tbaa !8
  %217 = load i8, ptr %26, align 1, !tbaa !8
  %218 = zext i8 %217 to i32
  %219 = add nsw i32 %46, %218
  %220 = icmp ult i32 %219, 256
  %221 = icmp sgt i32 %219, -1
  %222 = sext i1 %221 to i8
  %223 = trunc nuw i32 %219 to i8
  %224 = select i1 %220, i8 %223, i8 %222
  %225 = getelementptr inbounds nuw i8, ptr %41, i64 19
  store i8 %224, ptr %225, align 1, !tbaa !8
  %226 = load i8, ptr %27, align 1, !tbaa !8
  %227 = zext i8 %226 to i32
  %228 = add nsw i32 %46, %227
  %229 = icmp ult i32 %228, 256
  %230 = icmp sgt i32 %228, -1
  %231 = sext i1 %230 to i8
  %232 = trunc nuw i32 %228 to i8
  %233 = select i1 %229, i8 %232, i8 %231
  %234 = getelementptr inbounds nuw i8, ptr %41, i64 20
  store i8 %233, ptr %234, align 1, !tbaa !8
  %235 = load i8, ptr %28, align 1, !tbaa !8
  %236 = zext i8 %235 to i32
  %237 = add nsw i32 %46, %236
  %238 = icmp ult i32 %237, 256
  %239 = icmp sgt i32 %237, -1
  %240 = sext i1 %239 to i8
  %241 = trunc nuw i32 %237 to i8
  %242 = select i1 %238, i8 %241, i8 %240
  %243 = getelementptr inbounds nuw i8, ptr %41, i64 21
  store i8 %242, ptr %243, align 1, !tbaa !8
  %244 = load i8, ptr %29, align 1, !tbaa !8
  %245 = zext i8 %244 to i32
  %246 = add nsw i32 %46, %245
  %247 = icmp ult i32 %246, 256
  %248 = icmp sgt i32 %246, -1
  %249 = sext i1 %248 to i8
  %250 = trunc nuw i32 %246 to i8
  %251 = select i1 %247, i8 %250, i8 %249
  %252 = getelementptr inbounds nuw i8, ptr %41, i64 22
  store i8 %251, ptr %252, align 1, !tbaa !8
  %253 = load i8, ptr %30, align 1, !tbaa !8
  %254 = zext i8 %253 to i32
  %255 = add nsw i32 %46, %254
  %256 = icmp ult i32 %255, 256
  %257 = icmp sgt i32 %255, -1
  %258 = sext i1 %257 to i8
  %259 = trunc nuw i32 %255 to i8
  %260 = select i1 %256, i8 %259, i8 %258
  %261 = getelementptr inbounds nuw i8, ptr %41, i64 23
  store i8 %260, ptr %261, align 1, !tbaa !8
  %262 = load i8, ptr %31, align 1, !tbaa !8
  %263 = zext i8 %262 to i32
  %264 = add nsw i32 %46, %263
  %265 = icmp ult i32 %264, 256
  %266 = icmp sgt i32 %264, -1
  %267 = sext i1 %266 to i8
  %268 = trunc nuw i32 %264 to i8
  %269 = select i1 %265, i8 %268, i8 %267
  %270 = getelementptr inbounds nuw i8, ptr %41, i64 24
  store i8 %269, ptr %270, align 1, !tbaa !8
  %271 = load i8, ptr %32, align 1, !tbaa !8
  %272 = zext i8 %271 to i32
  %273 = add nsw i32 %46, %272
  %274 = icmp ult i32 %273, 256
  %275 = icmp sgt i32 %273, -1
  %276 = sext i1 %275 to i8
  %277 = trunc nuw i32 %273 to i8
  %278 = select i1 %274, i8 %277, i8 %276
  %279 = getelementptr inbounds nuw i8, ptr %41, i64 25
  store i8 %278, ptr %279, align 1, !tbaa !8
  %280 = load i8, ptr %33, align 1, !tbaa !8
  %281 = zext i8 %280 to i32
  %282 = add nsw i32 %46, %281
  %283 = icmp ult i32 %282, 256
  %284 = icmp sgt i32 %282, -1
  %285 = sext i1 %284 to i8
  %286 = trunc nuw i32 %282 to i8
  %287 = select i1 %283, i8 %286, i8 %285
  %288 = getelementptr inbounds nuw i8, ptr %41, i64 26
  store i8 %287, ptr %288, align 1, !tbaa !8
  %289 = load i8, ptr %34, align 1, !tbaa !8
  %290 = zext i8 %289 to i32
  %291 = add nsw i32 %46, %290
  %292 = icmp ult i32 %291, 256
  %293 = icmp sgt i32 %291, -1
  %294 = sext i1 %293 to i8
  %295 = trunc nuw i32 %291 to i8
  %296 = select i1 %292, i8 %295, i8 %294
  %297 = getelementptr inbounds nuw i8, ptr %41, i64 27
  store i8 %296, ptr %297, align 1, !tbaa !8
  %298 = load i8, ptr %35, align 1, !tbaa !8
  %299 = zext i8 %298 to i32
  %300 = add nsw i32 %46, %299
  %301 = icmp ult i32 %300, 256
  %302 = icmp sgt i32 %300, -1
  %303 = sext i1 %302 to i8
  %304 = trunc nuw i32 %300 to i8
  %305 = select i1 %301, i8 %304, i8 %303
  %306 = getelementptr inbounds nuw i8, ptr %41, i64 28
  store i8 %305, ptr %306, align 1, !tbaa !8
  %307 = load i8, ptr %36, align 1, !tbaa !8
  %308 = zext i8 %307 to i32
  %309 = add nsw i32 %46, %308
  %310 = icmp ult i32 %309, 256
  %311 = icmp sgt i32 %309, -1
  %312 = sext i1 %311 to i8
  %313 = trunc nuw i32 %309 to i8
  %314 = select i1 %310, i8 %313, i8 %312
  %315 = getelementptr inbounds nuw i8, ptr %41, i64 29
  store i8 %314, ptr %315, align 1, !tbaa !8
  %316 = load i8, ptr %37, align 1, !tbaa !8
  %317 = zext i8 %316 to i32
  %318 = add nsw i32 %46, %317
  %319 = icmp ult i32 %318, 256
  %320 = icmp sgt i32 %318, -1
  %321 = sext i1 %320 to i8
  %322 = trunc nuw i32 %318 to i8
  %323 = select i1 %319, i8 %322, i8 %321
  %324 = getelementptr inbounds nuw i8, ptr %41, i64 30
  store i8 %323, ptr %324, align 1, !tbaa !8
  %325 = load i8, ptr %38, align 1, !tbaa !8
  %326 = zext i8 %325 to i32
  %327 = add nsw i32 %46, %326
  %328 = icmp ult i32 %327, 256
  %329 = icmp sgt i32 %327, -1
  %330 = sext i1 %329 to i8
  %331 = trunc nuw i32 %327 to i8
  %332 = select i1 %328, i8 %331, i8 %330
  %333 = getelementptr inbounds nuw i8, ptr %41, i64 31
  store i8 %332, ptr %333, align 1, !tbaa !8
  %334 = getelementptr inbounds i8, ptr %41, i64 %1
  %335 = add nuw nsw i64 %40, 1
  %336 = icmp eq i64 %335, 32
  br i1 %336, label %337, label %39, !llvm.loop !11

337:                                              ; preds = %39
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
