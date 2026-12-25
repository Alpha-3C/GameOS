"""Extract only complete replay windows, excluding F2/F3 transition counters."""
import json
import re
import sys
from pathlib import Path

def summary(log):
    def pairs(text, a, b):
        return [[int(x), int(y)] for x, y in re.findall(
            rf"^{a}=(\d+)\n{b}=(\d+)", text, re.M)]
    def number(text, name):
        return int(re.search(rf"^{name}=(\d+)", text, re.M)[1])

    recording, *passes = log.split("TAPE play")
    changes = pairs(recording, "input_frame", "input_mask")
    hashes = pairs(recording, "checkpoint", "pixels")
    size = number(recording, "recorded")
    if len(changes) != number(recording, "changes") or len(hashes) != size // 60:
        raise ValueError("incomplete recording")
    if len(passes) != 3 or "pressure=1" not in recording:
        raise ValueError("expected three loaded runs")
    rows = []
    for i, section in enumerate(passes):
        run, end, _ = section.partition("TAPE end")
        if not end or pairs(run, "checkpoint", "pixels") != hashes or number(run, "first_diff"):
            raise ValueError(f"frame mismatch in policy {i}")
        row = {k:number(run,k) for k in ("mode","samples","p99","empty","delay")}
        if row["samples"] != size or row["mode"] != i:
            raise ValueError(row)
        rows.append(row)
    return dict(rom=number(recording,"rom_id"), frames=size, changes=changes,
                checkpoints=hashes, runs=rows)

if __name__ == "__main__":
    print(json.dumps(summary(Path(sys.argv[1]).read_text()), indent=2))
