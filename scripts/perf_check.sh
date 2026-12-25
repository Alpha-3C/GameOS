#!/bin/sh
# Run from the repository root in gameos-dev. Keep timing tests sequential.
set -eu
d=build/perf-check
mkdir -p "$d"
qemu-system-arm --version > "$d/env.txt"
arm-none-eabi-gcc --version >> "$d/env.txt"
measure() {
    case_id=$1
    name=$2
    make test CASE="$case_id" > "$d/$name.txt" 2>&1 || {
        tail "$d/$name.txt"
        exit 1
    }
    cp "build/results/$case_id.log" "$d/$name.log"
    tail -2 "$d/$name.txt"
}
for round in 1 2 3; do
    for t in PRESENT-001 PRESENT-002 PACE-001 PROF-004; do
        measure "$t" "$t-$round"
    done
done
measure COMPARE COMPARE
python3 scripts/compare.py "$d/COMPARE.log" > "$d/summary.json"
for round in 1 2; do
    python3 scripts/refill_compare.py > "$d/refill-$round.log" || {
        cat "$d/refill-$round.log"
        exit 1
    }
    cat "$d/refill-$round.log"
done
