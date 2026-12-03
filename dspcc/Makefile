LLVM_CONFIG ?= llvm-config-21
LLVM_BIN := $(shell $(LLVM_CONFIG) --bindir)
CXX = $(LLVM_BIN)/clang++
CXXFLAGS ?= -O2

SRCS ?= $(wildcard plugin/*.cpp)
PLUGIN_SRCS := $(SRCS) $(if $(filter %/RowVersion.cpp,$(SRCS)),,plugin/RowVersion.cpp)
OUT ?= plugin/libdsp.so
TESTS ?= plugin/test

.PHONY: all check
all: $(OUT)

$(OUT): $(PLUGIN_SRCS) plugin/Folds.h plugin/RowVersion.h
	@mkdir -p $(dir $@)
	$(CXX) $(shell $(LLVM_CONFIG) --cxxflags) $(CPPFLAGS) $(CXXFLAGS) \
	    -fPIC -shared $(PLUGIN_SRCS) -o $@ $(LDFLAGS) $(LDLIBS)

check: all
	DSPCC_PLUGIN=$(abspath $(OUT)) LLVM_BIN="$(LLVM_BIN)" PATH="$(LLVM_BIN):$$PATH" \
	    plugin/test/run.sh $(TESTS)
