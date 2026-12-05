build/check/abi/abi.elf: qemu/abi.s | build/tmp
	mkdir -p $(@D)
	$(A64_PREFIX)as $< -o $(@D)/abi.o
	$(A64_PREFIX)ld -Ttext=0x400000 -e ref $(@D)/abi.o -o $@

check-abi: asmverify build/check/abi/abi.elf build/cases/h264idct.elf
	qemu/abi.sh

check-conf2: asmverify build/inputs
	A64_PREFIX="$(A64_PREFIX)" qemu/conf2.sh

build/control/normalize.cpp: normalize.cpp qemu/soundness.mk | build/control
	sed 's/high - f->bias}/high - f->bias - 1}/' $< > $@
	! cmp -s $< $@

build/control/test-normalize: tests/normalize.cpp build/expr.o build/control/normalize.cpp
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) $(LDFLAGS) $^ $(LDLIBS) -o $@

check-normalize-control: build/control/test-normalize
	! $< 50 > build/control/normalize.log 2>&1
	grep 'under assumed bounds' build/control/normalize.log
	@echo "PASS planted off-by-one in assumeSigned caught"

check: check-abi check-conf2 check-normalize-control

.PHONY: check-abi check-conf2 check-normalize-control
