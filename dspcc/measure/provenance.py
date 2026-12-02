#!/usr/bin/env python3
"""Resolve checkasm registrations in an untimed copy linked with build B's objects."""

import csv
import re
import shlex
import subprocess
from collections import defaultdict
from pathlib import Path

ROOT = Path(__file__).resolve().parent
BUILD = ROOT / "build-B"
WORK = ROOT / "raw/provenance"
ELF = WORK / "registry"
CHECK = "tests/checkasm/checkasm"
HARNESS = "tests/checkasm/ext/src/checkasm"
SWOPS = "tests/checkasm/sw_ops"


def make_command(target, newer):
    output = subprocess.check_output(
        ["make", "-s", "-n", "V=1", "-W", newer, target], cwd=BUILD, text=True
    )
    for line in output.splitlines():
        args = shlex.split(line)
        if args[:1] == ["clang"] and "-o" in args and args[args.index("-o") + 1] == target:
            return args
    raise RuntimeError(f"Could not recover command for {target}")


def compile_copy(unit, contents):
    source = "src/" + unit + ".c"
    target = unit + ".o"
    args = make_command(target, source)
    copy = WORK / Path(source).name
    copy.write_text(contents)
    args[args.index(source)] = str(copy)
    args[args.index("-o") + 1] = str(copy.with_suffix(".o"))
    args[args.index("-MF") + 1] = str(copy.with_suffix(".d"))
    args.extend(["-iquote", str((BUILD / source).parent)])
    subprocess.run(args, cwd=BUILD, check=True)
    return str(copy.with_suffix(".o"))


def compile_registry():
    # sw_ops hashes a wrapper and CPU flags into the registration key. Preserve
    # the entry point and each continuation before checkasm deduplicates keys.
    ops_needle = '    if (!check_key(id, "%s", test->name))'
    ops_source = (BUILD / ("src/" + SWOPS + ".c")).read_text()
    # Include the chain definition in the private copy.
    ops = compile_copy(SWOPS, ops_source.replace(
        '#include "libswscale/uops.h"', '#include "libswscale/uops.h"\n#include "libswscale/ops_chain.h"'
    ).replace(ops_needle, """
    extern uintptr_t provenance_ops[32];
    extern int provenance_count;
    provenance_count = 1;
    provenance_ops[0] = (uintptr_t)comp_new->func;
    if (comp_new->free == ff_sws_op_chain_free_cb) {
        const SwsOpChain *chain = comp_new->priv;
        for (int n = 0; n < chain->num_impl; n++)
            provenance_ops[provenance_count++] = (uintptr_t)chain->impl[n].cont;
    }
""" + ops_needle))
    harness_source = (BUILD / ("src/" + HARNESS + ".c")).read_text()
    needle = "    v->cpu   = current.cpu;"
    decl = "uintptr_t provenance_ops[32];\nint provenance_count;\n"
    harness = compile_copy(HARNESS, harness_source.replace(
        "static CheckasmStats  stats;", decl + "static CheckasmStats  stats;"
    ).replace(needle, needle + r"""
    printf("map\t%s\t%s\t%s", current.test_name, name_buf, ver_suffix(v));
    if (!strcmp(current.test_name, "sw_ops")) {
        for (int n = 0; n < provenance_count; n++)
            printf("\t%lx", (unsigned long)provenance_ops[n]);
    } else if (!strcmp(current.test_name, "crc")) {
        printf("\tcrc%u", *(const uint32_t *)version);
    } else {
        printf("\t%lx", (unsigned long)version);
    }
    putchar('\n');
"""))
    return ops, harness


def build_registry():
    ops, harness = compile_registry()
    args = make_command(CHECK, HARNESS + ".o")
    args[args.index(SWOPS + ".o")] = ops
    args[args.index(HARNESS + ".o")] = harness
    args[args.index("-o") + 1] = str(ELF)
    subprocess.run(args + ["-no-pie"], cwd=BUILD, check=True)


def nasm_symbols():
    # FFmpeg strips NASM debug info. Match its globals to the source in each
    # object's generated dependency file, including template instantiations.
    objects = {}
    for dep in BUILD.glob("lib*/x86/**/*.d"):
        match = re.search(r"src/(\S+\.asm)\s", dep.read_text())
        if match and (obj := dep.with_suffix(".o")).is_file():
            objects[str(obj)] = match[1]
    lines = subprocess.check_output(
        ["nm", "-A", "-g", "--defined-only", *objects], text=True
    )
    result = {}
    for line in lines.splitlines():
        obj, _, entry = line.rpartition(":")
        value = entry.split()
        if len(value) == 3 and value[1] == "T":
            result[value[2]] = objects[obj]
    return result


def symbols(addresses, asm):
    proc = subprocess.run(
        ["/usr/lib/llvm-21/bin/llvm-addr2line", "-a", "-f", "-i", "-e", ELF],
        input="\n".join("0x" + address for address in addresses),
        capture_output=True, check=True, text=True
    )
    paths = {}
    # The final frame names the actual entry when its first instruction was inlined.
    for block in re.split(r"(?m)^0x", proc.stdout)[1:]:
        lines = block.splitlines()
        key, func, line = lines[0], lines[-2], lines[-1]
        for marker in ("/ffmpeg/", "/src/"):
            if marker in line:
                line = line.split(marker, 1)[1]
        paths[key] = func, asm.get(func, line.removeprefix("src/"))
    assert set(paths) == set(addresses)
    return paths


def wrapper_kernels(asm):
    # Many registered C wrappers call NASM, sometimes through a second wrapper.
    # Record the reachable kernels, retaining the entry point in the TSV.
    header = re.compile(r"^[0-9a-f]+ <([^>]+)>:$")
    branch = re.compile(r"\b(?:call|j\w+)\s+[0-9a-f]+ <([^+>]+)>$")
    isa = re.compile(r"_(?:sse\d*|ssse3|avx\d*|mmx(?:ext)?|fma3)(?:$|_)")
    edges = defaultdict(set)
    func = None
    with subprocess.Popen(["objdump", "-d", "--no-show-raw-insn", ELF],
                          stdout=subprocess.PIPE, text=True) as proc:
        for line in proc.stdout:
            if line.endswith(">:\n"):
                m = header.match(line.rstrip())
                func = m[1] if m and isa.search(m[1]) and m[1] not in asm else None
            elif func and (m := branch.search(line.rstrip())):
                edges[func].add(m[1])
        if proc.wait():
            raise RuntimeError("objdump failed")
    resolved = {func: {func} for func in asm}
    while True:
        changed = False
        for func, calls in edges.items():
            kernels = set().union(*(resolved.get(callee, ()) for callee in calls))
            if kernels and kernels != resolved.get(func):
                resolved[func] = kernels
                changed = True
        if not changed:
            return resolved


# These entries at the pinned revision implement the kernel in GNU inline asm.
INLINE_ASM = {
    "libavcodec/x86/fdct.c", "libavcodec/x86/lpc_init.c",
    "libavcodec/x86/mpeg4videodsp.c", "libavcodec/x86/mpegvideo.c",
    "libavcodec/x86/mpegvideoencdsp_init.c", "libavcodec/x86/vc1dsp_mmx.c",
    "libswscale/x86/rgb2rgb.c",
}

# Build B's line table and source both place x86/mathops.h's scalar cmov
# sequence in the per-pixel loop of these nominal C registrations.
INLINE_MEDIAN = {
    "add_hfyu_median_pred_int16_c", "add_median_pred_c",
    "pix_median_abs16_c", "pix_median_abs8_c",
    "sub_hfyu_median_pred_int16_c", "sub_median_pred_c",
}


def classify(suffix, parts, kernels):
    entry, source = parts[0]
    files = [path.split(":")[0] for _, path in parts]
    if all(p.endswith((".asm", ".S")) for p in files):
        return "simd", "NASM"
    if suffix == "c" and all(p.endswith((".c", ".h")) and "/x86/" not in p for p in files):
        if entry in INLINE_MEDIAN:
            return "scalar inline asm in C kernel", "mid_pred (libavcodec/x86/mathops.h:86)"
        return "c", ""
    if suffix != "c" and "/x86/" in source:
        if entry in kernels:
            return "simd", "|".join(sorted(kernels[entry]))
        if files[0] in INLINE_ASM:
            return "simd", "inline asm"
    return "review", ""


def main():
    WORK.mkdir(parents=True, exist_ok=True)
    build_registry()
    # --list-functions skips nested registrations in sbcdsp and mpeg4videodsp.
    with (WORK / "checks.log").open("w") as log:
        output = subprocess.check_output([ELF, "12345"], cwd=BUILD, stderr=log, text=True)
    rows = [line.split("\t")[1:] for line in output.splitlines() if line.startswith("map\t")]
    addresses = sorted({addr for row in rows
                        for addr in row[3:] if not addr.startswith("crc")})
    asm = nasm_symbols()
    info = symbols(addresses, asm)
    kernels = wrapper_kernels(asm)
    crc = {"crc0": ("av_crc", "libavutil/crc.c:0"),
           "crc1": ("ff_crc_clmul", "libavutil/x86/crc.asm:0"),
           "crc2": ("ff_crc_le_clmul", "libavutil/x86/crc.asm:0")}
    with (ROOT / "raw/provenance.tsv").open("w") as out:
        writer = csv.writer(out, delimiter="\t", lineterminator="\n")
        writer.writerow(("test", "function", "suffix", "kind", "symbol", "source", "kernel"))
        for test, name, suffix, *keys in rows:
            parts = [crc[k] if k.startswith("crc") else info[k] for k in keys]
            syms, paths = zip(*parts)
            group, kernel = classify(suffix, parts, kernels)
            writer.writerow((test, name, suffix, group, "|".join(syms), "|".join(paths), kernel))


if __name__ == "__main__":
    main()
