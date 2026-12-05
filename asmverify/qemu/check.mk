A64_PREFIX ?= aarch64-linux-gnu-
QEMU ?= qemu-aarch64
FFMPEG_BUILD ?=
FFMPEG_SRC ?= $(FFMPEG_BUILD)/src
FIX_DIFF ?= $(CURDIR)/../bugs/h264pred-aarch64/widen.diff
export QEMU

tables = $(FFMPEG_BUILD)/libavcodec/mathtables.o
refs = $(shell awk -F '[(), ]+' '{print "--globalize-symbol=" $$3}' qemu/pairs.def)
traps = -Wl,--defsym,av_log=unexpected_ffmpeg_call,--defsym,ff_h264_pred_init_aarch64=unexpected_ffmpeg_call

src = $(FFMPEG_SRC)/libavcodec
fix = $(FIX_DIFF)
ffinc = -I$(FFMPEG_BUILD) -I$(FFMPEG_SRC)
ffcflags = -D_ISOC11_SOURCE -D_FILE_OFFSET_BITS=64 -D_LARGEFILE_SOURCE \
           -D_POSIX_C_SOURCE=200112 -D_XOPEN_SOURCE=600 -DHAVE_AV_CONFIG_H -std=c17 \
           -fomit-frame-pointer -fno-pic -O1 -fno-tree-vectorize -fno-tree-slp-vectorize -fno-math-errno -w

build/cases: | build/tmp
	mkdir -p $@

build/cases/%_c.o: $(src)/%.c qemu/check.mk | build/cases
	$(A64_PREFIX)gcc $(ffinc) $(ffcflags) -MMD -MP -c $< -o $@

build/cases/%_neon.o: $(src)/aarch64/%_neon.S qemu/check.mk | build/cases
	$(A64_PREFIX)gcc $(ffinc) -MMD -MP -c $< -o $@

fixed = build/cases/libavcodec/aarch64/h264pred_neon.S
$(fixed): $(src)/aarch64/h264pred_neon.S $(fix) qemu/check.mk | build/cases
	mkdir -p $(@D)
	cp $< $(@D)/asmverify2-fixed.S
	patch --dry-run -f -F0 -p0 $(@D)/asmverify2-fixed.S < "$(fix)"
	patch -f -F0 -p0 $(@D)/asmverify2-fixed.S < "$(fix)"
	mv $(@D)/asmverify2-fixed.S $@

build/cases/h264pred-fixed_neon.o: $(fixed)
	$(A64_PREFIX)gcc $(ffinc) -MMD -MP -c $< -o $@

case_link = $(A64_PREFIX)ld -Ttext=0x400000 -e 0 --unresolved-symbols=ignore-all
build/cases/h264pred.elf build/cases/h264idct.elf: build/cases/%.elf: build/cases/%_neon.o build/cases/%_c.o $(tables)
	$(case_link) $^ -o $@

build/cases/h264pred-fixed.elf: build/cases/h264pred-fixed_neon.o build/cases/h264pred_c.o $(tables)
	$(case_link) $^ -o $@

-include $(wildcard build/cases/*.d)

cases: cases/h264pred.elf cases/h264pred-fixed.elf cases/h264idct.elf
.PHONY: cases

build/h264pred-ref.o: build/cases/h264pred_c.o qemu/pairs.def | build/tmp
	$(A64_PREFIX)objcopy $(refs) $< $@

build/harness.o: qemu/harness.c qemu/pairs.def | build/tmp
	$(A64_PREFIX)gcc -O2 -Wall -Wextra -std=c17 -c $< -o $@

build/harness: build/harness.o build/h264pred-ref.o build/cases/h264pred_neon.o $(tables)
	$(A64_PREFIX)gcc -no-pie $(traps) $^ -o $@

build/fixed-harness: build/harness.o build/h264pred-ref.o build/cases/h264pred-fixed_neon.o $(tables)
	$(A64_PREFIX)gcc -no-pie $(traps) $^ -o $@

build/inputs: qemu/inputs.cpp | build/tmp
	$(CXX) $(CXXFLAGS) $< -o $@

build/control: | build/tmp
	mkdir -p $@

build/control/altered.o: build/h264pred-ref.o qemu/mutate-ref.sh | build/control
	qemu/mutate-ref.sh $(A64_PREFIX)objdump $(A64_PREFIX)nm $< $@

build/control/altered.elf: build/cases/h264pred_neon.o build/control/altered.o $(tables)
	$(A64_PREFIX)ld -Ttext=0x400000 -e 0 --unresolved-symbols=ignore-all $^ -o $@

build/control/harness: build/harness.o build/control/altered.o build/cases/h264pred_neon.o $(tables)
	$(A64_PREFIX)gcc -no-pie $(traps) $^ -o $@

build/control/neon.cpp: neon.cpp qemu/check.mk | build/control
	sed 's/(shift - 1)/(shift - (d.width(a) != 16))/' $< > $@
	! cmp -s $< $@

build/control/neon.o: build/control/neon.cpp
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) -MMD -MP -c $< -o $@

-include build/control/neon.d

build/control/asmverify: $(filter-out build/neon.o,$(objects)) build/control/neon.o
	$(CXX) $(LDFLAGS) $^ $(LDLIBS) -o $@

qemu-tools: build/harness build/inputs build/cases/h264pred.elf

check-diff: asmverify qemu-tools build/fixed-harness build/cases/h264pred-fixed.elf
	qemu/difftest.sh
	CASE_ELF=build/cases/h264pred-fixed.elf CASE_HARNESS=build/fixed-harness DIFF_DIR=build/check/fixed/diff \
	    qemu/difftest.sh 500 ff_pred16x16_plane_neon_10

check-equivalence: asmverify build/harness build/cases/h264pred.elf build/fixed-harness build/cases/h264pred-fixed.elf
	qemu/equivalence.sh
	qemu/equivalence.sh fixed
	qemu/source-check.sh

check-negative: asmverify qemu-tools build/control/asmverify build/control/altered.elf build/control/harness
	qemu/negative.sh

check: check-diff check-equivalence check-negative

.PHONY: qemu-tools check-diff check-equivalence check-negative check

build/check/guards/fixtures.elf: qemu/guards.s | build/tmp
	mkdir -p $(@D)
	$(A64_PREFIX)as $< -o $(@D)/fixtures.o
	$(A64_PREFIX)ld -Ttext=0x400000 -e identity $(@D)/fixtures.o -o $@

check-guards: asmverify build/check/guards/fixtures.elf
	qemu/guards.sh

check: check-guards

.PHONY: check-guards

build/test-normalize: tests/normalize.cpp build/expr.o build/normalize.o
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) $(LDFLAGS) $^ $(LDLIBS) -o $@

check-normalize: build/test-normalize
	$<

check: check-normalize

.PHONY: check-normalize

check-lanes: asmverify build/inputs
	A64_PREFIX="$(A64_PREFIX)" qemu/lanes.sh

check: check-lanes

.PHONY: check-lanes

include qemu/idct.mk
include qemu/chroma.mk

cases/%.elf: build/cases/%.elf
	cp $< $@
