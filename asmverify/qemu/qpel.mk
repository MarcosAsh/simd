qpel_c = build/cases/h264qpel_c.o
qpel_neon = build/cases/h264qpel_neon.o
qpel_refs = $(shell awk -F '[(), ]+' '{print $$3}' qemu/qpel.def)

build/cases/h264qpel.elf: $(qpel_neon) $(qpel_c)
	$(case_link) $^ -o $@

cases: cases/h264qpel.elf

build/qpel-ref.o: $(qpel_c) qemu/qpel.def | build/tmp
	$(A64_PREFIX)objcopy $(addprefix --globalize-symbol=,$(qpel_refs)) $< $@

build/qpel-harness.o: qemu/qpel-harness.cpp qemu/qpel.def | build/tmp
	$(A64_PREFIX)g++ -O2 -std=c++17 -Wall -Wextra -c $< -o $@

build/qpel-harness: build/qpel-harness.o build/qpel-ref.o $(qpel_neon)
	$(A64_PREFIX)g++ -no-pie $^ -o $@

# negative control, put rounding biases 16 and 512 lowered by one
build/control/qpel/h264qpel_template.c: $(src)/h264qpel_template.c qemu/qpel.mk | build/control
	mkdir -p $(@D)
	cp $(src)/h264qpel.c $(@D)/h264qpel.c
	awk '/^#define op_put\(a, b\)/ {n += sub(/\+ 16\)>>5/, "+ 15)>>5")} \
	    /^#define op2_put\(a, b\)/ {n += sub(/\+ 512\)>>10/, "+ 511)>>10")} {print} \
	    END {if (n != 2) exit 1}' $< > $@.tmp
	mv $@.tmp $@

build/control/qpel/ref.o: build/control/qpel/h264qpel_template.c
	$(A64_PREFIX)gcc -I$(src) $(ffinc) $(ffcflags) -c $(@D)/h264qpel.c -o $@

build/control/qpel.elf: $(qpel_neon) build/control/qpel/ref.o
	$(case_link) $^ -o $@

build/control/qpel-ref.o: build/control/qpel/ref.o qemu/qpel.def
	$(A64_PREFIX)objcopy $(addprefix --globalize-symbol=,$(qpel_refs)) $< $@

build/control/qpel-harness: build/qpel-harness.o build/control/qpel-ref.o $(qpel_neon)
	$(A64_PREFIX)g++ -no-pie $^ -o $@

check-qpel-lanes: asmverify build/inputs
	A64_PREFIX="$(A64_PREFIX)" qemu/qpel.sh lanes

check-qpel-diff: asmverify build/inputs build/qpel-harness build/cases/h264qpel.elf
	qemu/qpel.sh diff

qpel_checks = $(addprefix check-qpel-,$(shell awk -F '[(), ]+' '{print $$3}' qemu/qpel.def))

$(qpel_checks): check-qpel-%: asmverify build/qpel-harness build/cases/h264qpel.elf
	qemu/qpel.sh check full $*

check-qpel-negative: asmverify build/control/qpel-harness build/control/qpel.elf
	qemu/qpel.sh check control put_h264_qpel8_mc20_8_c
	qemu/qpel.sh check control put_h264_qpel8_mc22_8_c

check-qpel-equivalence: $(qpel_checks)

check-qpel: check-qpel-lanes check-qpel-diff check-qpel-equivalence check-qpel-negative

check: check-qpel

.PHONY: check-qpel check-qpel-lanes check-qpel-diff check-qpel-equivalence check-qpel-negative \
        $(qpel_checks)
