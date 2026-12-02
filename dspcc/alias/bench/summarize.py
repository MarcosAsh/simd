"""Summarize checkasm's adjusted cycle modes for the 16 ranked inputs."""
import csv
import gzip
import json
import re
from collections import defaultdict
from pathlib import Path
from statistics import median

HERE = Path(__file__).resolve().parent
MEASURE = HERE.parents[1] / "measure"


def write_rows(name, rows):
    with (HERE / name).open("w") as out:
        writer = csv.DictWriter(out, fieldnames=rows[0], delimiter="\t", lineterminator="\n")
        writer.writeheader()
        writer.writerows(rows)


def main():
    causes = (MEASURE / "causes.md").read_text()
    names = re.findall(r"^\| `([^`]+)` \|[^\n]*? \| 1 \|", causes, re.M)
    assert len(names) == 16
    with (MEASURE / "gap.tsv").open() as f:
        ranking = {d["function"]: d for d in csv.DictReader(f, delimiter="\t")}
    samples = []
    measurements = defaultdict(dict)
    for path in sorted((HERE / "raw").glob("*.json.gz")):
        phase, group, variant, repeat, _ = path.stem.split("_")
        data = json.loads(gzip.decompress(path.read_bytes()))
        assert data["numFailed"] == 0 and data["numChecked"] > 0
        for name in names:
            if name not in data["functions"]:
                continue
            versions = data["functions"][name]["versions"]
            isa = ranking[name]["best_asm_isa"]
            c, asm = (versions[x]["adjustedCycles"]["mode"] for x in ("c", isa))
            valid = all(versions[x]["rawCycles"]["lowerCI"] > data["nopCycles"]["upperCI"]
                        and versions[x]["adjustedCycles"]["mode"] > 0 for x in ("c", isa))
            batches = versions["c"]["rawCycles"]["rawData"]
            batch_rates = [s["cycles"] / s["iters"] for s in batches if s["iters"] >= 8]
            raw_rate = median(batch_rates) - data["nopCycles"]["mode"] if batch_rates else None
            samples.append(dict(phase=phase, variant=variant, repeat=repeat, function=name,
                                c=c, asm=asm, isa=isa, resolved=int(valid), batch_ticks=raw_rate))
            measurements[phase, name, variant][int(repeat)] = c, asm, valid, raw_rate
    write_rows("samples.tsv", samples)
    rows = []
    for phase in sorted({s["phase"] for s in samples}):
        for name in names:
            for p, n, variant in sorted(measurements):
                if (p, n) != (phase, name):
                    continue
                runs = measurements[p, n, variant]
                control = measurements[p, n, "baseline"]
                shared = sorted(set(runs) & set(control))
                if not shared:
                    continue
                c = median(runs[i][0] for i in shared)
                asm = median(control[i][1] for i in shared)
                b = median(control[i][0] for i in shared)
                if min(c, b, asm) <= 0:
                    raise ValueError(f"unresolved medians for {n}")
                ratios = [control[i][0] / runs[i][0] for i in shared if runs[i][0] > 0]
                rate_ids = [i for i in shared if runs[i][3] and control[i][3]]
                sensitivity = (median(control[i][3] for i in rate_ids) / median(runs[i][3] for i in rate_ids)
                               if rate_ids else float("nan"))
                rows.append(dict(phase=p, function=n, variant=variant, repeats=len(shared),
                    b_ticks=f"{b:.2f}", c_ticks=f"{c:.2f}", baseline_asm_ticks=f"{asm:.2f}",
                    isa=ranking[n]["best_asm_isa"], speedup=f"{b/c:.3f}",
                    gap_closed_pct=f"{100*(b-c)/(b-asm):.1f}", residual_c_asm=f"{c/asm:.2f}",
                    pair_min=f"{min(ratios):.2f}", pair_max=f"{max(ratios):.2f}",
                    resolved_pairs=sum(control[i][2] and runs[i][2] for i in shared),
                    batch_speedup=f"{sensitivity:.3f}", batch_pairs=len(rate_ids)))
    write_rows("results.tsv", rows)


if __name__ == "__main__":
    main()
