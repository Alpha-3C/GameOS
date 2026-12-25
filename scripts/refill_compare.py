"""Compare refill thresholds in disposable MUSIC builds. Run inside gameos-dev."""
from pathlib import Path
import re
import shutil
import subprocess
import tempfile

def measure(low):
    with tempfile.TemporaryDirectory() as tmp:
        root = Path(tmp)
        for name in ("src", "tests"):
            shutil.copytree(name, root/name)
        for name in ("resources", "scripts"):
            (root/name).symlink_to(Path(name).resolve())
        shutil.copy("Makefile", root)
        def patch(file, old, new):
            path = root/"src"/file
            text = path.read_text()
            if text.count(old) != 1:
                raise ValueError(f"check instrumentation at {file}: {old}")
            path.write_text(text.replace(old, new))

        # MUSIC 的第一个工作线程是 producer。只数真正的阻塞唤醒。
        patch("thread.c", "void unpark(unsigned id) {", """
volatile unsigned producer_wakes;
void unpark(unsigned id) {
    if (id == 1) ++producer_wakes;""")
        patch("music.c", "--water==2", f"--water=={low}")
        patch("music.c", "played = 0; ++loops;", """
            extern volatile unsigned producer_wakes;
            log_number("blocks=", length / BLOCK);
            log_number("producer_wakes=", producer_wakes);
            log_number("empty=", underruns);
            played = 0; ++loops;""")
        run = subprocess.run(["make", "test", "CASE=MUSIC"], cwd=root,
                             stdout=subprocess.PIPE, text=True, timeout=90)
        if run.returncode:
            raise RuntimeError(run.stdout)
        log = (root/"build/results/MUSIC.log").read_text()
        def value(name):
            return int(re.search(rf"^{name}=(\d+)$", log, re.M)[1])
        print(f"low={low} high=6", run.stdout.splitlines()[-2], log, sep="\n", flush=True)
        return value("blocks"), value("producer_wakes"), value("empty")

if __name__ == "__main__":
    a, b = measure(5), measure(2)
    if a[0] != b[0] or not 0 < b[1] < a[1]:
        raise ValueError((a,b))
    print(f"queue empty: {a[2]} -> {b[2]}")
    print(f"PASS wake reduction: {a[1]} -> {b[1]}, reduction {100*(1-b[1]/a[1]):.1f}%")
