// RUN: %dspcc -O3 -flto=thin --target=x86_64-linux-gnu -mssse3 -c %s -o %t.o
// RUN: llvm-dis %t.o -o - | FileCheck %s --check-prefix=PRE --implicit-check-not=pmul.hr
// RUN: llvm-lto2 run -O3 %t.o -r=%t.o,rounded_product,px -o %t.stock
// RUN: llvm-objdump -d %t.stock.1 | FileCheck %s --check-prefix=STOCK --implicit-check-not=pmulhrsw
// RUN: llvm-lto2 run -O3 -load-pass-plugin=%plugin %t.o -r=%t.o,rounded_product,px -o %t.dsp
// RUN: llvm-objdump -d %t.dsp.1 | FileCheck %s --check-prefix=DSP
// RUN: %if lld %{ %dspcc -flto=thin -O3 -fuse-ld=lld -Wl,--load-pass-plugin=%plugin -nostdlib -shared %t.o -o %t.so %}
// RUN: %if lld %{ llvm-objdump -d %t.so | FileCheck %s --check-prefix=DSP %}

typedef short words __attribute__((vector_size(16)));
typedef int wide __attribute__((vector_size(32)));

// PRE-LABEL: define {{.*}}@rounded_product(
// PRE: mul {{.*}}<8 x i32>
// STOCK-LABEL: <rounded_product>:
// DSP-LABEL: <rounded_product>:
// DSP: pmulhrsw
words rounded_product(words a, words b) {
  wide product =
      __builtin_convertvector(a, wide) * __builtin_convertvector(b, wide);
  return __builtin_convertvector((product + 16384) >> 15, words);
}
