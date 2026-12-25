"""Launch bare-metal images and inspect QEMU's actual outputs."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import re
import socket
import subprocess
import sys
import tempfile
import time
import wave
from PIL import Image
from session import exercise, verify_music
import extensions

OUT = Path("build/results").resolve()
EXTRA = ["MENU-001","MENU-002","MENU-003",'REWIND-001','REWIND-002','REWIND-003','SAVE-001','SAVE-002','SAVE-003','REPLAY-001','COMPARE','PROF-001','PROF-002','PROF-003','PROF-004','PROF-005',"SCHED-003"]
CASES = {**{k: ("SAVE-002" if k=="SAVE-002" else "LIVE","PLAY: ready") for k in EXTRA},
    **{f"FS-00{i}": ("FS", f"FS-00{i} ok") for i in range(1,5)},
    **{f"REPLAY-00{i}": ("REJECT", f"REPLAY-00{i} ok") for i in (2,3)},
    "RESCUE": ("LIVE","PLAY: ready"),
    **{k:(k,"PRESENT ready") for k in ("PRESENT-001","PRESENT-002")},
    "PACE-001": ("PACE-001","PACE start"),
    "SYNC": ("SYNC", "SYNC: passed"),
    "MUSIC": ("MUSIC", "MUSIC: ready"),
    "PLAY": ("PLAY", "PLAY: ready"),
    "LIVE": ("LIVE", "PLAY: ready"),
    "KEYS": ("KEYS", "KEYS: ready"),
    "SCHED": ("SCHED", "SCHED: preempted"),
    "BOOT": ("kernel", "BOOT: GameOS ready"),
    "LCD": ("lcd", "LCD: bars ready"),
    "AUDIO": ("audio", "AUDIO: submitted"),
    "GBA": ("gba", "GBA: finished"),
    "PAGE": ("PAGE", "PAGE: recovered"),
    "HEAP": ("HEAP", "HEAP: merged"),
    "IRQ": ("IRQ", "IRQ: resumed"),
    "FAULT": ("FAULT", "PANIC: halted"),
}


def command(channel, name, **args):
    channel.write(json.dumps({"execute": name, "arguments": args}).encode() + b"\n")
    while True:
        reply = json.loads(channel.readline())
        if "error" in reply:
            raise RuntimeError(reply["error"])
        if "return" in reply:
            return reply["return"]


def key(channel, name, down):
    event = {"type": "key", "data": {"key": {"type": "qcode", "data": name}, "down": down}}
    command(channel, "input-send-event", events=[event])


def check_keys(channel, log, path):
    def position():
        command(channel, "screendump", filename=str(path))
        im = Image.open(path).convert("RGB")
        im.save(OUT / "KEYS.png")
        return next(x for x in range(480) if im.getpixel((x, 180)) == (85, 237, 195))
    x = position()
    key(channel, "right", True)
    time.sleep(.16)
    mid = position()
    time.sleep(.16)
    key(channel, "right", False)
    time.sleep(.08)
    stop = position()
    time.sleep(.12)
    if not (x < mid < stop == position()):
        raise ValueError((x, mid, stop, log.read_text()))
    key(channel, "left", True)
    time.sleep(.14)
    key(channel, "left", False)
    time.sleep(.08)
    if position() >= stop or "down=16\nup=16\ndown=32\nup=32" not in log.read_text():
        raise ValueError(log.read_text())
    return f"x={x},{mid},{stop}, stationary after release"


def check_image(case, path):
    image = Image.open(path).convert("RGB")
    image.save(OUT / (case + ".png"))
    if image.size != (480, 320):
        raise ValueError(f"unexpected LCD dimensions {image.size}")
    if case == "LCD":
        samples = [image.getpixel((x, 160)) for x in (60, 180, 300, 420)]
        expected = [(255,0,0), (0,255,0), (0,0,255), (255,255,255)]
        if samples != expected:
            raise ValueError(f"bad bars: {samples}")
    else:
        # Golden RGB digest of the inspected Level 1 frame, without any host UI.
        digest = hashlib.sha256(image.tobytes()).hexdigest()
        if digest != "253fe73f508e160fcba10c73903f98a5b09e3d7d5cbcff67297a708c3bec75db":
            raise ValueError(f"unexpected frame 600: {digest}")
    return f"{image.size} {len(set(image.getdata()))} colors"


def check_audio(path):
    with wave.open(str(path)) as w:
        if (w.getnchannels(), w.getframerate(), w.getsampwidth()) != (2, 48000, 2):
            raise ValueError(w.getparams())
        raw = w.readframes(w.getnframes())
    with wave.open("cache/probe.wav") as w:
        source = w.readframes(w.getnframes())
    samples = memoryview(raw).cast("h")
    left = samples[::2].tobytes()
    if left != samples[1::2].tobytes():
        raise ValueError("mismatched stereo channels")
    # Compare non-silent windows of the source to the captured device stream.
    hits = sum(left.count(source[i:i+512]) >= 2 for i in range(24000, 96000, 4096))
    if hits < 12 or len(raw) < 48000 * 4 * 2:
        raise ValueError(f"only {hits} matching windows, bytes={len(raw)}")
    return f"{len(raw)/192000:.2f}s, {hits} matching windows"


def run(case, gui, record=False, soak=False):
    image, marker = CASES[case]
    name = "soak" if soak else "recording" if record else case
    capture = OUT / (name + ".wav")
    backend = "none,id=out"
    if case in ("AUDIO", "MUSIC", "LIVE","RESCUE") or case in EXTRA:
        if gui:
            backend = "pa,id=out,server=" + os.environ["PULSE_SERVER"]
        else:
            capture.unlink(missing_ok=True)
            backend = f"wav,id=out,path={capture},out.frequency=48000"
    args = ["qemu-system-arm", "-M", "vexpress-a9,audiodev=out", "-cpu", "cortex-a9",
            "-m", "128M", "-smp", "1", "-accel", "tcg", "-nic", "none",
            "-device", f"loader,file=build/{image}.elf,cpu-num=0",
            "-audiodev", backend, "-display", "gtk" if gui else "none", "-monitor", "none"]
    if gui:
        subprocess.run(args + ["-serial", "stdio"], check=True)
        return "GUI exited"

    log = OUT / (name + ".log")
    log.write_text("")
    with tempfile.TemporaryDirectory() as tmp, socket.socket(socket.AF_UNIX) as sock:
        destination = log
        log = Path(tmp) / "uart.log"
        log.touch()
        qmp = tmp + "/qmp"
        args += ["-serial", f"file:{log}", "-qmp", f"unix:{qmp},server=on,wait=off"]
        process = subprocess.Popen(args)
        try:
            limit = time.monotonic() + 40
            while marker not in log.read_text():
                if process.poll() is not None or time.monotonic() > limit or "FAIL" in log.read_text():
                    raise RuntimeError(f"missing {marker}: {log.read_text()}")
                time.sleep(0.05)
            text = log.read_text()
            if not text.startswith("BOOT: kernel_main\nBOOT: BSS zero\n"):
                raise ValueError(text)
            sock.settimeout(5)
            sock.connect(qmp)
            channel = sock.makefile("rwb", buffering=0)
            json.loads(channel.readline())
            command(channel, "qmp_capabilities")
            result = marker
            if case.startswith(("PRESENT-","PACE-")):
                import present
                result=present.measure(case,command,channel,tmp,OUT,log)
                if "FAIL" in log.read_text(): raise ValueError(log.read_text())
            if case=="RESCUE":
                import demo
                result=demo.record(channel,log,OUT,tmp,command,key)
            if case in EXTRA:
                result = extensions.check(case,channel,log,OUT,tmp,command,key)
            if case in ("MUSIC", "PLAY", "LIVE"):
                result = exercise(case, channel, log, OUT, tmp, command, key, record, soak)
            if case == "KEYS":
                result = check_keys(channel, log, Path(tmp) / "keys.ppm")
            if case == "FAULT":
                match = re.search(r"target=(\d+)\nPANIC vector=1\npc=(\d+)\ncpsr=(\d+)\n", text)
                if not match or match[1] != match[2] or int(match[3]) & 31 != 19:
                    raise ValueError(text)
                result += f" at {int(match[2]):#x}"
            if case in ("LCD", "GBA"):
                path = OUT / (case + ".ppm")
                command(channel, "screendump", filename=str(path))
                result = check_image(case, path)
                path.unlink()
            if case == "GBA":
                frames = [int(x) for x in re.findall(r"frame=(\d+)", text)]
                if frames != [1, *range(30, 601, 30)]:
                    raise ValueError(frames)
                result += f", frames={frames}"
            if case == "AUDIO":
                time.sleep(0.35)
            if case != "MENU-003":
                command(channel, "quit")
            if process.wait(timeout=5):
                raise RuntimeError("QEMU failed on shutdown")
            if case in ("LIVE", "MUSIC"):
                result += ", " + verify_music(capture)
            if case.startswith(("SAVE-","REWIND-","RESCUE","MENU-001")):
                with wave.open(str(capture)) as w:
                    pcm=memoryview(w.readframes(w.getnframes())).cast("h")[::2].tobytes()
                src=Path("resources/loop.pcm").read_bytes()
                if len(pcm)<20000 or not (src*(len(pcm)//len(src)+1)).startswith(pcm):
                    raise ValueError("music discontinuity")
                result+=f", continuous PCM {len(pcm)/96000:.2f}s"
            return check_audio(capture) if case == "AUDIO" else result
        finally:
            if process.poll() is None:
                process.kill()
                process.wait()
            destination.write_bytes(log.read_bytes())


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("--case", choices=CASES)
    parser.add_argument("--gui", action="store_true")
    parser.add_argument("--record", action="store_true")
    parser.add_argument("--soak", action="store_true")
    options = parser.parse_args()
    if options.soak and (options.case != "LIVE" or options.gui or options.record):
        parser.error("--soak requires --case LIVE without --gui or --record")
    OUT.mkdir(parents=True, exist_ok=True)
    failed = 0
    cases = [options.case] if options.case else list(CASES)
    for case in cases:
        try:
            print("PASS", case, run(case, options.gui, options.record, options.soak), flush=True)
        except Exception as exc:
            print("FAIL", case, exc, flush=True)
            failed += 1
    if not options.gui:
        print(f"{len(cases)-failed}/{len(cases)} passed")
    sys.exit(bool(failed))
