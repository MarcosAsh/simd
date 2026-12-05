chroma_c = build/cases/h264chroma_c.o
chroma_neon = build/cases/h264cmc_neon.o
chroma_refs = $(shell awk -F '[(), ]+' '{print $$3}' qemu/chroma.def)
chroma_trap = -Wl,--defsym,ff_h264chroma_init_aarch64=unexpected_ffmpeg_call

build/cases/h264chroma.elf: $(chroma_neon) $(chroma_c)
	$(case_link) $^ -o $@

cases: cases/h264chroma.elf

build/chroma-ref.o: $(chroma_c) qemu/chroma.def | build/tmp
	$(A64_PREFIX)objcopy $(addprefix --globalize-symbol=,$(chroma_refs)) $< $@

build/chroma-harness.o: qemu/chroma-harness.cpp qemu/chroma.def | build/tmp
	$(A64_PREFIX)g++ -O2 -std=c++17 -Wall -Wextra -c $< -o $@

build/chroma-harness: build/chroma-harness.o build/chroma-ref.o $(chroma_neon)
	$(A64_PREFIX)g++ -no-pie $(chroma_trap) $^ -o $@

# Negative control: the C reference with the rounding constant 32 changed to 31.
build/control/chroma/h264chroma_template.c: $(src)/h264chroma_template.c qemu/chroma.mk | build/control
	mkdir -p $(@D)
	cp $(src)/h264chroma.c $(@D)/h264chroma.c
	awk '/^#define op_(avg|put)\(/ {n += sub(/\(b\) \+ 32\)/, "(b) + 31)")} {print} \
	    END {if (n != 2) exit 1}' $< > $@.tmp
	mv $@.tmp $@

build/control/chroma.o: build/control/chroma/h264chroma_template.c
	$(A64_PREFIX)gcc $(ffinc) -I$(src) $(ffcflags) -c $(<D)/h264chroma.c -o $@

build/control/chroma.elf: $(chroma_neon) build/control/chroma.o
	$(case_link) $^ -o $@

build/control/chroma-ref.o: build/control/chroma.o qemu/chroma.def
	$(A64_PREFIX)objcopy $(addprefix --globalize-symbol=,$(chroma_refs)) $< $@

build/control/chroma-harness: build/chroma-harness.o build/control/chroma-ref.o $(chroma_neon)
	$(A64_PREFIX)g++ -no-pie $(chroma_trap) $^ -o $@

chroma_tools = asmverify build/inputs build/chroma-harness build/cases/h264chroma.elf

check-chroma-lanes: asmverify build/inputs
	A64_PREFIX="$(A64_PREFIX)" qemu/chroma.sh lanes

chroma_syms = $(shell awk -F '[(), ]+' '{print $$3, $$4}' qemu/chroma.def)
chroma_diffs = $(addprefix check-chroma-diff-,$(chroma_syms))

$(chroma_diffs): check-chroma-diff-%: $(chroma_tools)
	qemu/chroma.sh diff $*

check-chroma-diff: $(chroma_diffs)

chroma_runs = $(foreach h,2 4 8 16,$(addsuffix -$(h),$(chroma_refs))) $(addsuffix -4-n16,$(chroma_refs))
chroma_checks = $(addprefix check-chroma-,$(chroma_runs))

$(chroma_checks): check-chroma-%: $(chroma_tools)
	set -- $(subst -, ,$*); qemu/chroma.sh check $$1 $$2 $$(echo $${3:-16} | tr n -)

check-chroma-equivalence: $(chroma_checks)
	qemu/chroma.sh summary

check-chroma-negative: $(chroma_tools) build/control/chroma.elf build/control/chroma-harness
	qemu/chroma.sh control

check: check-chroma-lanes check-chroma-diff check-chroma-equivalence check-chroma-negative

.PHONY: check-chroma-lanes check-chroma-diff check-chroma-equivalence check-chroma-negative
.PHONY: $(chroma_diffs) $(chroma_checks)

# x and y symbolic within one branch class: both nonzero, one of them zero, or both zero.
chroma_classes = $(addprefix check-chroma-symbolic-,$(chroma_runs))

$(chroma_classes): check-chroma-symbolic-%: $(chroma_tools)
	set -- $(subst -, ,$*); qemu/chroma.sh symbolic $$1 $$2 $$(echo $${3:-16} | tr n -)

check-chroma-symbolic: $(chroma_classes)

check: check-chroma-symbolic

.PHONY: check-chroma-symbolic $(chroma_classes)
