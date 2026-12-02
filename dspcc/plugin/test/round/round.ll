; RUN: opt -load-pass-plugin=%plugin -passes=dsp-late -mtriple=x86_64-linux-gnu -mattr=+ssse3 -S "%s" | FileCheck "%s" --check-prefixes=SSSE3,KEEP
; RUN: opt -load-pass-plugin=%plugin -passes=dsp-late -mtriple=aarch64-linux-gnu -mattr=+neon -S "%s" | FileCheck "%s" --check-prefixes=NEON,KEEP
; RUN: opt -load-pass-plugin=%plugin -passes=dsp-late -mtriple=x86_64-linux-gnu -mattr=+sse2,-ssse3,-avx2 -S "%s" | FileCheck "%s" --check-prefix=DISABLED --implicit-check-not=call
; RUN: opt -load-pass-plugin=%plugin -passes='forceattrs,function(dsp-late)' -force-attribute=noimplicitfloat -mtriple=x86_64 -mattr=+ssse3 -S %s | FileCheck %s --check-prefix=DISABLED --implicit-check-not=call
; RUN: opt -load-pass-plugin=%plugin -passes='forceattrs,function(dsp-late)' -force-attribute=noimplicitfloat -mtriple=aarch64 -mattr=+neon -S %s | FileCheck %s --check-prefix=DISABLED --implicit-check-not=call
; RUN: opt -load-pass-plugin=%plugin -passes=dsp-late -mtriple=aarch64-linux-gnu -mattr=-neon -S "%s" | FileCheck "%s" --check-prefix=DISABLED --implicit-check-not=call
; RUN: sed 's/) {$/) "aarch64_pstate_sm_enabled" {/' "%s" | opt -load-pass-plugin=%plugin -passes=dsp-late -mtriple=aarch64-linux-gnu -mattr=+neon,+sme -S | FileCheck "%s" --check-prefix=DISABLED --implicit-check-not=call
; RUN: opt -load-pass-plugin=%plugin -passes=dsp-late -mtriple=aarch64-linux-gnu -mattr=+sme,+sve -force-streaming -enable-fixedwidth-autovec-in-streaming-mode -aarch64-sve-vector-bits-min=256 -S %s | FileCheck %s --check-prefix=DISABLED --implicit-check-not=call

define <8 x i8> @clip(<8 x i16> %x) {
; DISABLED: define <8 x i8> @clip(
; SSSE3-LABEL: define <8 x i8> @clip(
; SSSE3: call <8 x i16> @llvm.x86.ssse3.pmul.hr.sw.128(<8 x i16> %x, <8 x i16> splat (i16 512))
; NEON-LABEL: define <8 x i8> @clip(
; NEON: [[BYTE:%.*]] = call <8 x i8> @llvm.aarch64.neon.sqrshrun.v8i8(<8 x i16> %x, i32 6)
; NEON-NEXT: ret <8 x i8> [[BYTE]]
  %wide = sext <8 x i16> %x to <8 x i32>
  %biased = add <8 x i32> %wide, splat (i32 32)
  %q = ashr <8 x i32> %biased, splat (i32 6)
  %fits = icmp ult <8 x i32> %q, splat (i32 256)
  %nonneg = icmp sgt <8 x i16> %x, splat (i16 -33)
  %limit = sext <8 x i1> %nonneg to <8 x i32>
  %clipped = select <8 x i1> %fits, <8 x i32> %q, <8 x i32> %limit
  %byte = trunc <8 x i32> %clipped to <8 x i8>
  ret <8 x i8> %byte
}

define <8 x i16> @round_product(<8 x i16> %a, <8 x i16> %b) {
; SSSE3-LABEL: define <8 x i16> @round_product(
; SSSE3: [[WORD:%.*]] = call <8 x i16> @llvm.x86.ssse3.pmul.hr.sw.128(<8 x i16> %a, <8 x i16> %b)
; SSSE3-NEXT: ret <8 x i16> [[WORD]]
; NEON-LABEL: define <8 x i16> @round_product(
; NEON-NOT: call
; NEON: ret <8 x i16> %word
  %x = sext <8 x i16> %a to <8 x i32>
  %y = sext <8 x i16> %b to <8 x i32>
  %product = mul <8 x i32> %x, %y
  %biased = add <8 x i32> %product, splat (i32 16384)
  %q = ashr <8 x i32> %biased, splat (i32 15)
  %word = trunc <8 x i32> %q to <8 x i16>
  ret <8 x i16> %word
}

define <8 x i8> @wrong_sign_cutoff(<8 x i16> %x) {
; KEEP-LABEL: define <8 x i8> @wrong_sign_cutoff(
; KEEP-NOT: call
; KEEP: ret <8 x i8> %byte
  %wide = sext <8 x i16> %x to <8 x i32>
  %biased = add <8 x i32> %wide, splat (i32 32)
  %q = ashr <8 x i32> %biased, splat (i32 6)
  %fits = icmp ult <8 x i32> %q, splat (i32 256)
  %nonneg = icmp sgt <8 x i16> %x, splat (i16 -34)
  %limit = sext <8 x i1> %nonneg to <8 x i32>
  %clipped = select <8 x i1> %fits, <8 x i32> %q, <8 x i32> %limit
  %byte = trunc <8 x i32> %clipped to <8 x i8>
  ret <8 x i8> %byte
}

define <8 x i8> @clip_other_input(<8 x i16> %x, <8 x i16> %other) {
; KEEP-LABEL: define <8 x i8> @clip_other_input(
; KEEP-NOT: call
; KEEP: ret <8 x i8> %byte
  %wide = sext <8 x i16> %x to <8 x i32>
  %biased = add <8 x i32> %wide, splat (i32 32)
  %q = ashr <8 x i32> %biased, splat (i32 6)
  %fits = icmp ult <8 x i32> %q, splat (i32 256)
  %nonneg = icmp sgt <8 x i16> %other, splat (i16 -33)
  %limit = sext <8 x i1> %nonneg to <8 x i32>
  %clipped = select <8 x i1> %fits, <8 x i32> %q, <8 x i32> %limit
  %byte = trunc <8 x i32> %clipped to <8 x i8>
  ret <8 x i8> %byte
}

define <8 x i16> @ties_down(<8 x i16> %a, <8 x i16> %b) {
; KEEP-LABEL: define <8 x i16> @ties_down(
; KEEP-NOT: call
; KEEP: ret <8 x i16> %word
  %x = sext <8 x i16> %a to <8 x i32>
  %y = sext <8 x i16> %b to <8 x i32>
  %product = mul <8 x i32> %x, %y
  %biased = add <8 x i32> %product, splat (i32 16383)
  %q = lshr <8 x i32> %biased, splat (i32 15)
  %word = trunc <8 x i32> %q to <8 x i16>
  ret <8 x i16> %word
}

define <8 x i16> @unsigned_factor(<8 x i16> %a, <8 x i16> %b) {
; KEEP-LABEL: define <8 x i16> @unsigned_factor(
; KEEP-NOT: call
; KEEP: ret <8 x i16> %word
  %x = sext <8 x i16> %a to <8 x i32>
  %y = zext <8 x i16> %b to <8 x i32>
  %product = mul <8 x i32> %x, %y
  %biased = add <8 x i32> %product, splat (i32 16384)
  %q = lshr <8 x i32> %biased, splat (i32 15)
  %word = trunc <8 x i32> %q to <8 x i16>
  ret <8 x i16> %word
}

define <8 x i16> @wrapping_product(<8 x i16> %a, <8 x i16> %b) {
; KEEP-LABEL: define <8 x i16> @wrapping_product(
; KEEP-NOT: call
; KEEP: ret <8 x i16> %word
  %x = sext <8 x i16> %a to <8 x i24>
  %y = sext <8 x i16> %b to <8 x i24>
  %product = mul <8 x i24> %x, %y
  %biased = add <8 x i24> %product, splat (i24 16384)
  %q = ashr <8 x i24> %biased, splat (i24 15)
  %word = trunc <8 x i24> %q to <8 x i16>
  ret <8 x i16> %word
}

define <4 x i8> @clip4(<4 x i16> %x) {
; NEON-LABEL: define <4 x i8> @clip4(
; NEON: [[NARROW:%.*]] = call <8 x i8> @llvm.aarch64.neon.sqrshrun.v8i8
; NEON-NEXT: [[FROZEN:%.*]] = freeze <8 x i8> [[NARROW]]
; NEON-NEXT: bitcast <8 x i8> [[FROZEN]] to <2 x i32>
  %wide = sext <4 x i16> %x to <4 x i32>
  %biased = add <4 x i32> %wide, splat (i32 32)
  %q = ashr <4 x i32> %biased, splat (i32 6)
  %fits = icmp ult <4 x i32> %q, splat (i32 256)
  %nonneg = icmp sgt <4 x i16> %x, splat (i16 -33)
  %limit = sext <4 x i1> %nonneg to <4 x i32>
  %clipped = select <4 x i1> %fits, <4 x i32> %q, <4 x i32> %limit
  %byte = trunc <4 x i32> %clipped to <4 x i8>
  ret <4 x i8> %byte
}

define <4 x i16> @min_coef(<4 x i16> %x) {
; NEON-LABEL: define <4 x i16> @min_coef(
; NEON-NOT: call
; NEON: ret <4 x i16> %word
  %wide = sext <4 x i16> %x to <4 x i32>
  %product = mul <4 x i32> %wide, <i32 2, i32 -32768, i32 32767, i32 -9>
  %biased = add <4 x i32> %product, splat (i32 16384)
  %q = ashr <4 x i32> %biased, splat (i32 15)
  %word = trunc <4 x i32> %q to <4 x i16>
  ret <4 x i16> %word
}

define <4 x i16> @wide_coef(<4 x i16> %x) {
; KEEP-LABEL: define <4 x i16> @wide_coef(
; KEEP-NOT: call
; KEEP: ret <4 x i16> %word
  %wide = sext <4 x i16> %x to <4 x i32>
  %product = mul <4 x i32> splat (i32 32768), %wide
  %biased = add <4 x i32> %product, splat (i32 16384)
  %q = ashr <4 x i32> %biased, splat (i32 15)
  %word = trunc <4 x i32> %q to <4 x i16>
  ret <4 x i16> %word
}

define <4 x i16> @shared_product(ptr %out, <4 x i16> %x) {
; KEEP-LABEL: define <4 x i16> @shared_product(
; KEEP-NOT: call
; KEEP: ret <4 x i16> %word
  %wide = sext <4 x i16> %x to <4 x i32>
  %product = mul <4 x i32> %wide, splat (i32 -12345)
  store <4 x i32> %product, ptr %out
  %biased = add <4 x i32> %product, splat (i32 16384)
  %q = ashr <4 x i32> %biased, splat (i32 15)
  %word = trunc <4 x i32> %q to <4 x i16>
  ret <4 x i16> %word
}
