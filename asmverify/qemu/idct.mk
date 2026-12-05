idct_c = build/cases/h264idct_c.o
idct_neon = build/cases/h264idct_neon.o
idct_src = $(src)/aarch64/h264idct_neon.S

build/idct-harness.o: qemu/idct-harness.cpp qemu/idct.def | build/tmp
	$(A64_PREFIX)g++ -O2 -std=c++17 -Wall -Wextra -c $< -o $@

build/idct-harness: build/idct-harness.o $(idct_c) $(idct_neon)
	$(A64_PREFIX)g++ -no-pie $^ -o $@

build/control/idct.o: $(idct_src) $(idct_neon) qemu/idct.mk | build/control
	awk '/^function ff_h264_idct_dc_add_neon,/ {dc=1} /^endfunc/ {dc=0} \
	    dc && /strh[[:space:]]+w3,[[:space:]]*\[x1\]/ {n++; next} \
	    {print} END {if(n!=1) exit 1}' $< > $(@D)/asmverify2-idct.S
	$(A64_PREFIX)gcc $(ffinc) -I$(dir $<) -c $(@D)/asmverify2-idct.S -o $@

build/control/idct.elf: build/control/idct.o $(idct_c)
	$(A64_PREFIX)ld -Ttext=0x400000 -e 0 $^ -o $@

build/control/idct-harness: build/idct-harness.o $(idct_c) build/control/idct.o
	$(A64_PREFIX)g++ -no-pie $^ -o $@

check-idct-diff: asmverify build/inputs build/idct-harness build/cases/h264idct.elf
	qemu/idct.sh diff

idct_refs = $(shell awk -F '[(), ]+' '{print $$3}' qemu/idct.def)
idct_runs = $(foreach s,8 16,$(addprefix full-$(s)-,$(idct_refs)) \
              $(foreach d,transform box,$(addprefix $(d)-$(s)-,$(filter-out %_dc_add_8_c,$(idct_refs))))) \
            $(addprefix full-n16-,$(filter %_dc_add_8_c,$(idct_refs))) \
            $(addprefix transform-n16-,$(filter-out %_dc_add_8_c,$(idct_refs)))
idct_checks = $(addprefix check-idct-,$(idct_runs))

$(idct_checks): check-idct-%: asmverify build/idct-harness build/cases/h264idct.elf
	qemu/idct.sh check $(subst -, ,$*)

check-idct-equivalence: $(idct_checks)

check-idct-negative: asmverify build/control/idct-harness build/control/idct.elf
	qemu/idct.sh check control 8 ff_h264_idct_dc_add_8_c

check: check-idct-diff check-idct-equivalence check-idct-negative

.PHONY: check-idct-diff check-idct-equivalence check-idct-negative $(idct_checks)

build/test-h264: tests/h264.cpp build/expr.o build/h264.o
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) $(LDFLAGS) $^ $(LDLIBS) -o $@

check-h264-bounds: build/test-h264
	$<

check: check-h264-bounds
.PHONY: check-h264-bounds
