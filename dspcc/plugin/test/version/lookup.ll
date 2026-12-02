; RUN: opt -load-pass-plugin=%plugin -passes=dsp-version -verify-each -S %s -o %t
; RUN: FileCheck %s --check-prefix=LOOKUP < %t
; RUN: opt -passes='always-inline,function(instcombine,simplifycfg)' -verify-each -S %t | FileCheck %s --check-prefix=GUARD
; RUN: sed 's/ptr noundef %%dst/ptr noalias noundef %%dst/' %s | opt -load-pass-plugin=%plugin -passes=dsp-version -S | FileCheck %s --check-prefix=SKIP
; RUN: sed '/^  %%pixel = /i\  call void @effect(ptr %%dst)' %s | opt -load-pass-plugin=%plugin -passes=dsp-version -S | FileCheck %s --check-prefix=SKIP
; RUN: sed 's/internal constant \[5 x i8\]/internal global [5 x i8]/' %s | opt -load-pass-plugin=%plugin -passes=dsp-version -S | FileCheck %s --check-prefix=SKIP
; RUN: sed 's/ptr %%dst.row, i64 %%stride/ptr %%dst.row, i64 -32/' %s | opt -load-pass-plugin=%plugin -passes=dsp-version -S | FileCheck %s --check-prefix=SKIP
; RUN: sed 's/%%next.y, 16/%%next.y, 1/' %s | opt -load-pass-plugin=%plugin -passes=dsp-version -S | FileCheck %s --check-prefix=SKIP
; RUN: sed 's/) alwaysinline {/) cold alwaysinline {/' %s | opt -load-pass-plugin=%plugin -passes=dsp-version -S | FileCheck %s --check-prefix=SKIP
; RUN: sed 's/e-p:64:64-i64/e-p:64:64-i16:32-i64/' %s | opt -load-pass-plugin=%plugin -passes=dsp-version -S | FileCheck %s --check-prefix=SKIP
; RUN: sed -e '/^  %%next.src = /i\  %%id = call token @llvm.coro.id(i32 8, ptr null, ptr null, ptr null) nounwind willreturn memory(none)' -e '/^  ret i8 %%last.row/i\  call i1 @llvm.coro.alloc(token %%id)' %s | opt -load-pass-plugin=%plugin -passes='verify,function(dsp-version),verify' -S | FileCheck %s --check-prefix=SKIP

; SKIP-LABEL: define {{.*}}@classify(
; SKIP-NOT: !alias.scope
; SKIP-NOT: @llvm.experimental.noalias.scope.decl
; SKIP: ret i8

target datalayout = "e-p:64:64-i64:64-n8:16:32:64-S128"
target triple = "x86_64-pc-linux-gnu"

@classes = internal constant [5 x i8] c"\01\02\00\03\04"
declare void @effect(ptr)
declare token @llvm.coro.id(i32, ptr, ptr, ptr)
declare i1 @llvm.coro.alloc(token)

define internal i8 @classify(ptr noundef %dst, i64 noundef %stride, ptr noundef %src, ptr noundef %table) alwaysinline {
; LOOKUP-LABEL: define internal i8 @classify(
; LOOKUP: call {{.*}} @llvm.umul.with.overflow.i64
; LOOKUP: call void @llvm.experimental.noalias.scope.decl(metadata ![[S:[0-9]+]])
; LOOKUP: %pixel = load i8, ptr %src.x, align 1{{$}}
; LOOKUP: store i8 %result, ptr %dst.x, align 1{{$}}
; LOOKUP: load i8, ptr %src.x{{[^,]*}}, align 1, !noalias ![[S]]
; LOOKUP: load i16, ptr %entry{{[^,]*}}, align 2, !noalias ![[S]]
; LOOKUP: store i8 {{.*}}, !alias.scope ![[S]]
entry:
  br label %row
row:
  %y = phi i32 [ 0, %entry ], [ %next.y, %end.row ]
  %src.row = phi ptr [ %src, %entry ], [ %next.src, %end.row ]
  %dst.row = phi ptr [ %dst, %entry ], [ %next.dst, %end.row ]
  br label %col
col:
  %x = phi i64 [ 0, %row ], [ %next.x, %col ]
  %src.x = getelementptr inbounds i8, ptr %src.row, i64 %x
  %pixel = load i8, ptr %src.x, align 1
  %masked = and i8 %pixel, 3
  %class = zext i8 %masked to i64
  %map.x = getelementptr inbounds [5 x i8], ptr @classes, i64 0, i64 %class
  %mapped = load i8, ptr %map.x, align 1
  %index = zext i8 %mapped to i64
  %entry.ptr = getelementptr inbounds i16, ptr %table, i64 %index
  %offset = load i16, ptr %entry.ptr, align 2
  %byte = trunc i16 %offset to i8
  %result = add i8 %pixel, %byte
  %dst.x = getelementptr inbounds i8, ptr %dst.row, i64 %x
  store i8 %result, ptr %dst.x, align 1
  %next.x = add nuw nsw i64 %x, 1
  %last.x = icmp eq i64 %next.x, 32
  br i1 %last.x, label %end.row, label %col
end.row:
  %last.pixel = phi i8 [ %result, %col ]
  %next.src = getelementptr i8, ptr %src.row, i64 32
  %next.dst = getelementptr i8, ptr %dst.row, i64 %stride
  %next.y = add nuw nsw i32 %y, 1
  %last.y = icmp eq i32 %next.y, 16
  br i1 %last.y, label %exit, label %row
exit:
  %last.row = phi i8 [ %last.pixel, %end.row ]
  ret i8 %last.row
}

define void @adjacent() {
; GUARD-LABEL: define void @adjacent()
; GUARD: call void @llvm.experimental.noalias.scope.decl
; GUARD: store i8 {{.*}}, !alias.scope
  call i8 @classify(ptr inttoptr (i64 8192 to ptr), i64 32, ptr inttoptr (i64 8704 to ptr), ptr inttoptr (i64 8182 to ptr))
  ret void
}

define void @source_overlap() {
; GUARD-LABEL: define void @source_overlap()
; GUARD-NOT: @llvm.experimental.noalias.scope.decl
; GUARD: store i8 {{.*}}, align 1{{$}}
  call i8 @classify(ptr inttoptr (i64 8192 to ptr), i64 32, ptr inttoptr (i64 8703 to ptr), ptr inttoptr (i64 4096 to ptr))
  ret void
}

define void @table_overlap() {
; GUARD-LABEL: define void @table_overlap()
; GUARD-NOT: @llvm.experimental.noalias.scope.decl
; GUARD: store i8 {{.*}}, align 1{{$}}
  call i8 @classify(ptr inttoptr (i64 8193 to ptr), i64 32, ptr inttoptr (i64 12288 to ptr), ptr inttoptr (i64 8184 to ptr))
  ret void
}

define void @negative_stride() {
; GUARD-LABEL: define void @negative_stride()
; GUARD-NOT: @llvm.experimental.noalias.scope.decl
; GUARD: store i8 {{.*}}, align 1{{$}}
  call i8 @classify(ptr inttoptr (i64 8192 to ptr), i64 -32, ptr inttoptr (i64 12288 to ptr), ptr inttoptr (i64 4096 to ptr))
  ret void
}

define void @multiply_overflow() {
; GUARD-LABEL: define void @multiply_overflow()
; GUARD-NOT: @llvm.experimental.noalias.scope.decl
; GUARD: store i8 {{.*}}, align 1{{$}}
  call i8 @classify(ptr inttoptr (i64 8192 to ptr), i64 1229782938247303442, ptr inttoptr (i64 12288 to ptr), ptr inttoptr (i64 4096 to ptr))
  ret void
}

define void @end_overflow() {
; GUARD-LABEL: define void @end_overflow()
; GUARD-NOT: @llvm.experimental.noalias.scope.decl
; GUARD: store i8 {{.*}}, align 1{{$}}
  call i8 @classify(ptr inttoptr (i64 -256 to ptr), i64 32, ptr inttoptr (i64 12288 to ptr), ptr inttoptr (i64 4096 to ptr))
  ret void
}
