"""Join checkasm's per-run estimates by test, function and implementation."""

import csv
import json
import math
from collections import Counter, defaultdict
from pathlib import Path
from statistics import median


ROOT = Path(__file__).resolve().parent
RAW = ROOT / "raw"
GAP_HEADER = ("test", "function", "c_cycles_A", "c_cycles_B", "best_asm_isa",
              "asm_cycles", "ratio_B")


def as_tsv(path, header, rows):
    with path.open("w") as stream:
        writer = csv.writer(stream, delimiter="\t", lineterminator="\n")
        writer.writerow(header)
        writer.writerows(rows)


def read_run(run, excluded):
    path = RAW / f"{run}.json"
    with path.open() as stream:
        report = json.load(stream)
    if report["numFailed"]:
        raise ValueError(f"{path} contains check failures")
    if report["config"] != {"benchUsec": 1000, "seed": 12345, "repeat": 1}:
        raise ValueError(f"{path} used a different benchmark configuration")
    nop = report["nopCycles"]
    if nop["unit"] != "cycle":
        raise ValueError(f"{path} does not report cycles")
    estimates = {}
    unresolved = set()
    for function, entry in report["functions"].items():
        test = entry["testName"]
        for suffix, timing in entry["versions"].items():
            key = test, function, suffix
            raw = timing["rawCycles"]
            cycles = timing["adjustedCycles"]
            value = cycles["mode"]
            if cycles["unit"] != "cycle" or raw["unit"] != "cycle":
                raise ValueError(f"unexpected timing unit in {key} in {path}")
            if not math.isfinite(value) or value <= 0:
                reason = "nonpositive or nonfinite adjusted cycles"
            elif cycles["mean"] <= 1.00001e-30:
                reason = "raw timing at or below NOP"
            elif raw["lowerCI"] <= nop["upperCI"]:
                reason = "raw 95% interval overlaps or falls below NOP"
            else:
                estimates[key] = value
                continue
            estimates[key] = value if math.isfinite(value) and value > 0 else 0.0
            unresolved.add(key)
            excluded.append((*key, run, reason))
    if not estimates:
        raise ValueError(f"no timed versions in {run}")
    print(f"{run} checked {report['numChecked']} registrations, timed {len(estimates)}, "
          f"unresolved timings {len(unresolved)}, NOP {nop['mode']:.3f} cycles")
    return estimates, unresolved


def read_inventory(build):
    registered = set()
    path = RAW / f"{build}.functions"
    for line in path.read_text().splitlines():
        name, sep, versions = line.rpartition(" (")
        if not sep or not versions.endswith(")"):
            raise ValueError(f"bad function inventory in {path}: {line!r}")
        for suffix in versions[:-1].split(", "):
            registered.add((name, suffix))
    return registered


def read_provenance():
    kinds = {}
    with (RAW / "provenance.tsv").open() as stream:
        for row in csv.DictReader(stream, delimiter="\t"):
            key = row["test"], row["function"], row["suffix"]
            if key in kinds:
                raise ValueError(f"duplicate provenance for {key}")
            kinds[key] = row["kind"]
    return kinds


def summarize_spread(caption, values):
    # Every entry is the full three-run range divided by its median.
    ordered = sorted(values)
    p90 = ordered[math.ceil(0.9 * len(ordered)) - 1]
    above = sum(value > 0.1 for value in ordered)
    print(f"{caption} repeat range/median: median {median(ordered):.1%}, "
          f"p90 {p90:.1%}, above 10% {above}/{len(ordered)}")


def main():
    excluded = []
    runs = {}
    versions = set()
    unresolved = {}
    all_tests = set()
    kinds = read_provenance()
    owners = {(function, suffix): test for test, function, suffix in kinds}
    for build in ("A", "B"):
        build_versions = set()
        for repeat in (1, 2, 3):
            run = f"{build}{repeat}"
            runs[run], unresolved[run] = read_run(run, excluded)
            build_versions.update(runs[run])
        registered = read_inventory(build)
        timed = {(function, suffix) for _, function, suffix in build_versions}
        registered.update(timed)  # --list-functions misses nested registrations.
        names = {name for name, _ in registered}
        timed_names = {name for name, _ in timed}
        print(f"{build} registered {len(names)} functions / {len(registered)} versions, "
              f"never timed {len(names - timed_names)} functions / {len(registered - timed)} versions")
        for function, suffix in sorted(registered - timed):
            excluded.append((owners.get((function, suffix), ""), function, suffix,
                             build, "registered, never timed"))
        tests = set((RAW / f"{build}.tests").read_text().splitlines())
        all_tests.update(tests)
        unmeasured_tests = sorted(tests - {test for test, _, _ in build_versions})
        print(f"{build} tests with no timings ({len(unmeasured_tests)}/{len(tests)}): "
              + (", ".join(unmeasured_tests) or "none"))
        versions.update(build_versions)

    asm_medians = defaultdict(list)
    c_medians = {}
    spreads = {}
    missing_asm = set()
    for key in sorted(versions):
        test, function, suffix = key
        kind = kinds.get(key)
        if kind != ("c" if suffix == "c" else "simd"):
            excluded.append((*key, "A/B", f"provenance: {kind or 'unresolved'}"))
            continue
        for build in ("A", "B") if suffix == "c" else ("B",):
            repeats = [f"{build}{i}" for i in (1, 2, 3)]
            values = [runs[r][key] for r in repeats if key in runs[r]]
            if len(values) < 3:
                excluded.append((*key, build, f"{len(values)}/3 repeat timings"))
                if suffix != "c":
                    missing_asm.add((test, function))
                continue
            mid = median(values)
            usable = all(key not in unresolved[r] for r in repeats)
            if usable:
                spreads[build, *key] = (max(values) - min(values)) / mid
            if suffix == "c":
                if usable:
                    c_medians[build, test, function] = mid
            else:
                asm_medians[test, function].append((mid, suffix, usable))

    rows = []
    skips = Counter()
    for test, function in sorted({key[:2] for key in versions}):
        a = c_medians.get(("A", test, function))
        b = c_medians.get(("B", test, function))
        choices = asm_medians[test, function]
        best = min(choices) if choices else None
        if a is None or b is None or not best or not best[2] or (test, function) in missing_asm:
            missing = []
            if a is None:
                missing.append("A C")
            if b is None:
                missing.append("B C")
            if not best:
                missing.append("B SIMD")
            elif not best[2]:
                missing.append("resolved fastest B SIMD")
            if (test, function) in missing_asm:
                missing.append("three repeats for every timed B SIMD candidate")
            reason = "missing eligible " + ", ".join(missing)
            skips[reason] += 1
            excluded.append((test, function, "", "row", reason))
            continue
        asm, suffix, _ = best
        rows.append((test, function, a, b, suffix, asm, b / asm))

    if not rows:
        raise ValueError("no complete C/SIMD pairs")
    rows.sort(key=lambda row: (-row[-1], row[0], row[1]))
    as_tsv(ROOT / "gap.tsv", GAP_HEADER,
           ((test, fn, f"{a:.10g}", f"{b:.10g}", suffix.removeprefix("x86_"),
             f"{asm:.10g}", f"{ratio:.10g}") for test, fn, a, b, suffix, asm, ratio in rows))
    as_tsv(RAW / "exclusions.tsv", ("test", "function", "suffix", "scope", "reason"), sorted(excluded))
    print(f"{len(rows)} ranked functions, {sum(skips.values())} timed functions omitted")
    unranked_tests = sorted(all_tests - {row[0] for row in rows})
    print(f"Tests with no ranked pair ({len(unranked_tests)}/{len(all_tests)}): "
          + (", ".join(unranked_tests) or "none"))
    for reason, count in sorted(skips.items()):
        print(f"  {count} {reason}")
    for build in ("A", "B"):
        summarize_spread(f"{build} C", [spreads[build, t, f, "c"] for t, f, *_ in rows])
    summarize_spread("B selected SIMD", [spreads["B", t, f, s] for t, f, _, _, s, _, _ in rows])


if __name__ == "__main__":
    main()
