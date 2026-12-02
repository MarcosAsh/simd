import multiprocessing
import os
from pathlib import Path
from shlex import quote

import lit.formats

multiprocessing.set_start_method("spawn", force=True)
config.name = "dspcc"
config.test_format = lit.formats.ShTest()
config.suffixes = [".ll", ".c", ".test"]

root = Path(__file__).resolve().parents[2]
config.substitutions.append(("%dspcc", quote(str(root / "dspcc"))))
plugin = os.environ.get("DSPCC_PLUGIN", str(root / "plugin" / "libdsp.so"))
config.environment["DSPCC_PLUGIN"] = plugin
config.substitutions.append(("%plugin", quote(plugin)))

cpuinfo = Path("/proc/cpuinfo")
if cpuinfo.is_file() and "avx2" in cpuinfo.read_text().split():
    config.available_features.add("host-avx2")

if any((Path(d) / "ld.lld").is_file() for d in lit_config.path):
    config.available_features.add("lld")
