; RUN: llvm-link "%S/../../../alias/sao/vvc-baseline.ll" "%S/../../../alias/vp/baseline/tm_16x16_c.pre-lv.ll" "%S/../../../alias/vp/baseline/tm_32x32_c.pre-lv.ll" "%S/../../../alias/vp/baseline/put_vp8_epel8_h6_c.pre-lv.ll" "%S/../../../alias/vp/baseline/put_vp8_epel8_v6_c.pre-lv.ll" -o %t
; RUN: opt -load-pass-plugin=%plugin -passes=dsp-version -verify-each -S %t | FileCheck %s

; CHECK-LABEL: define hidden void @sao_edge_filter_8(
; CHECK: call void @llvm.experimental.noalias.scope.decl(metadata ![[SAO:[0-9]+]])
; CHECK: load i16, {{.*}}, !noalias ![[SAO]]
; CHECK: store i8 {{.*}}, !alias.scope ![[SAO]]
; CHECK-LABEL: define hidden void @tm_16x16_c(
; CHECK: call void @llvm.experimental.noalias.scope.decl(metadata ![[TM16:[0-9]+]])
; CHECK: load i8, {{.*}}, !noalias ![[TM16]]
; CHECK: store i8 {{.*}}, !alias.scope ![[TM16]]
; CHECK-LABEL: define hidden void @tm_32x32_c(
; CHECK: call void @llvm.experimental.noalias.scope.decl(metadata ![[TM32:[0-9]+]])
; CHECK: load i8, {{.*}}, !noalias ![[TM32]]
; CHECK: store i8 {{.*}}, !alias.scope ![[TM32]]
; CHECK-LABEL: define hidden void @put_vp8_epel8_h6_c(
; CHECK: call void @llvm.experimental.noalias.scope.decl(metadata ![[H6:[0-9]+]])
; CHECK: load i8, {{.*}}, !noalias ![[H6]]
; CHECK: store i8 {{.*}}, !alias.scope ![[H6]]
; CHECK-LABEL: define hidden void @put_vp8_epel8_v6_c(
; CHECK: call void @llvm.experimental.noalias.scope.decl(metadata ![[V6:[0-9]+]])
; CHECK: load i8, {{.*}}, !noalias ![[V6]]
; CHECK: store i8 {{.*}}, !alias.scope ![[V6]]
