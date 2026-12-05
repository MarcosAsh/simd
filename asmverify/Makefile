include qemu/need.mk
LLVM_CONFIG ?= llvm-config-21
CXX = $(shell $(LLVM_CONFIG) --bindir)/clang++
CPPFLAGS += -I. -isystem $(shell $(LLVM_CONFIG) --includedir) -D_GNU_SOURCE
CXXFLAGS += -O2 -g -std=c++17 -Wall -Wextra -Wpedantic
LDFLAGS += $(shell $(LLVM_CONFIG) --ldflags)
LDLIBS += $(shell $(LLVM_CONFIG) --libs --system-libs)
export TMPDIR := $(CURDIR)/build/tmp
objects = $(addprefix build/,main.o machine.o expr.o solver.o normalize.o h264.o scalar.o neon.o)

all: asmverify

asmverify: $(objects)
	$(CXX) $(LDFLAGS) $^ $(LDLIBS) -o $@

build/%.o: %.cpp | build/tmp
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) -MMD -MP -c $< -o $@

build/tmp:
	mkdir -p $@

-include $(objects:.o=.d)
include qemu/check.mk
include qemu/qpel.mk

.PHONY: all
include qemu/soundness.mk
