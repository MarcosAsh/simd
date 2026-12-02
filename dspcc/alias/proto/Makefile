LLVM_CONFIG ?= llvm-config-21
CXX = clang++-21
export TMPDIR := $(CURDIR)/out

out/libBoundedLookup.so: BoundedLookup.cpp
	mkdir -p out
	$(CXX) $(shell $(LLVM_CONFIG) --cxxflags) -O2 -shared -fPIC $< -o $@ $(shell $(LLVM_CONFIG) --ldflags --libs core analysis passes transformutils)

.PHONY: verify
verify: out/libBoundedLookup.so
	opt-21 -load-pass-plugin=$< -passes='require<globals-aa>,function(bounded-lookup,loop-vectorize)' -verify-each -pass-remarks=loop-vectorize -S ../sao/vvc-baseline.ll -o out/test-vvc.ll
	rg -q 'load <16 x i8>' out/test-vvc.ll
	opt-21 -load-pass-plugin=$< -passes='require<globals-aa>,function(bounded-lookup,print<access-info>)' -disable-output ../sao/vvc-baseline.ll 2>out/vvc.access
