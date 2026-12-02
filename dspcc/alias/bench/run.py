"""Relink isolated variants with build B's checkasm and rotate their run order."""
import argparse
import gzip
import json
import os
from pathlib import Path
import shlex
import subprocess
import time

HERE = Path(__file__).resolve().parent
ROOT = HERE.parent
BUILD = ROOT.parent / "measure/build-B"
TESTS = {
    "sao": [("*sao", "*sao_edge_*_8")],
    "vp": [("vp8dsp", "vp8_put_epel8_*6"), ("vp9dsp", "vp9_tm_*_8bpp")],
}


def objects(group, variant):
    if group == "sao":
        if variant == "proto":
            return [ROOT / f"proto/out/{c}.o" for c in ("hevc", "vvc")]
        return [ROOT / f"sao/{c}-{variant}.o" for c in ("hevc", "vvc")]
    return [ROOT / f"vp/{variant}/{obj}.o" for obj in ("vp8dsp", "vp9dsp_8bpp")]


def link(group, variant):
    cmd = shlex.split((HERE / "link.txt").read_text())
    exe = HERE / "bin" / f"{group}-{variant}"
    cmd[cmd.index("-o") + 1] = str(exe)
    idx = cmd.index("libavcodec/libavcodec.a")
    cmd[idx:idx] = map(str, objects(group, variant))
    subprocess.run(cmd, cwd=BUILD, check=True)
    return exe


def cpu_stat():
    return [line for line in Path("/proc/stat").read_text().splitlines()
            if line.startswith(("cpu6 ", "cpu7 "))]


def run(exe, group, phase, variant, repeat, duration):
    for test, pattern in TESTS[group]:
        base = HERE / "raw" / f"{phase}_{group}_{variant}_{repeat}_{test.strip('*')}"
        target = base.with_suffix(".json.gz")
        if target.exists():
            previous = json.loads(gzip.decompress(target.read_bytes()))
            config = previous["config"]
            if (config["benchUsec"], config["seed"], config["functionPattern"],
                config["testPattern"]) != (duration, 12345, pattern, test):
                raise ValueError(f"Use a new phase for different settings: {base.name}")
            continue
        cmd = ["taskset", "-c", "6", exe, f"--test={test}", f"--function={pattern}",
               "--bench", "--json", f"--duration={duration}", "12345"]
        for attempt in range(4):
            start, before = time.time(), cpu_stat()
            log_path = base.with_suffix(".log")
            try:
                with log_path.open("wb") as log:
                    raw = subprocess.check_output(cmd, cwd=HERE, stderr=log, timeout=30)
                break
            except subprocess.TimeoutExpired:
                log_path.rename(base.with_suffix(f".timeout-{attempt}.log"))
        else:
            raise RuntimeError(f"checkasm timed out four times for {base.name}")
        end, after = time.time(), cpu_stat()
        data = json.loads(raw)
        if data["numFailed"] or not data["numChecked"]:
            raise ValueError(f"checkasm failed in {base}")
        pending = target.with_suffix(".part")
        pending.write_bytes(gzip.compress(raw, mtime=0))
        pending.replace(target)
        with (HERE / "order.jsonl").open("a") as file:
            print(json.dumps(dict(run=base.name, start=start, end=end,
                                  before=before, after=after)), file=file)
        print(base.name, data["numChecked"], flush=True)


def main():
    p = argparse.ArgumentParser(__doc__)
    p.add_argument("group", choices=TESTS)
    p.add_argument("variants", nargs="+")
    p.add_argument("--phase", default="main")
    p.add_argument("--rounds", type=int, default=5)
    p.add_argument("--duration", type=int, default=10000)
    args = p.parse_args()
    for folder in ("bin", "tmp", "raw"):
        (HERE / folder).mkdir(exist_ok=True)
    os.environ["TMPDIR"] = str(HERE / "tmp")
    programs = {v: link(args.group, v) for v in args.variants}
    for repeat in range(1, args.rounds + 1):
        shift = (repeat - 1) % len(args.variants)
        order = args.variants[shift:] + args.variants[:shift]
        for v in order:
            run(programs[v], args.group, args.phase, v, repeat, args.duration)


if __name__ == "__main__":
    main()
