"""Drive real keyboard inputs and sample the PL111 output over QMP."""
from pathlib import Path
import time
import re
import wave
from PIL import Image


def exercise(case, channel, log, out, tmp, command, key, record=False, soak=False):
    duration = 180 if soak else 65 if record else {"PLAY": 21, "MUSIC": 20, "LIVE": 24}[case]
    actions = []
    def tap(at, name, length=.09):
        actions.extend([(at, name, True), (at + length, name, False)])
    if case != "PLAY":
        for at in (2, 2.7, 5, 5.6) if case == "MUSIC" else (14, 15, 19, 19.7):
            tap(at, "m")
    if case != "MUSIC":
        for base in range(0, duration, 10):
            for i in range(4, 10):
                tap(base+i, "ret" if base == 0 and i == 4 else "z")
            for i in ([] if (record or soak) else range(6 if not base else 0, 10)):
                tap(base+i+.18, "right" if i % 2 == 0 else "left", .32)
    if soak:
        for t in (35, 55, 105, 125):
            tap(t, "f3")
    actions.sort(reverse=True)
    ppm = Path(tmp) / "frame.ppm"
    positions, times = [], []
    held = None
    last_game = 0
    folder = out / "record"
    if record:
        folder.mkdir(exist_ok=True)
    start = time.monotonic()
    next_frame = 0
    while (elapsed := time.monotonic() - start) < duration:
        while actions and actions[-1][0] <= elapsed:
            _, name, down = actions.pop()
            key(channel, name, down)
        if elapsed >= next_frame and case != "MUSIC":
            command(channel, "screendump", filename=str(ppm))
            im = Image.open(ppm).convert("RGB")
            if record:
                im.save(folder / f"{len(times):04}.png", compress_level=1)
                times.append(elapsed)
            # In the supplied ROM only the paddle has bright cyan in this strip.
            xs = [x for x in range(480) if im.getpixel((x, 298)) == (0, 255, 255)]
            if xs:
                last_game = elapsed
                positions.append(min(xs))
                if len(positions) == 1 or positions[-1] != positions[-2]:
                    im.save(out / f"{case}.png")
            if record or soak:
                # 录制时用屏幕中的黑边白球引导方向键，仍经 QEMU 键盘输入。
                ball = im.tobytes().find(bytes(6) + b"\xff"*36 + bytes(6), 480*3*32)
                desired = None
                if xs and ball >= 0:
                    dx = ball // 3 % 480 + 8 - (min(xs) + 28)
                    desired = "left" if dx < -5 else "right" if dx > 5 else None
                if held != desired:
                    if held:
                        key(channel, held, False)
                    if desired:
                        key(channel, desired, True)
                    held = desired
            next_frame = elapsed + (1/15 if record or soak else .15)
        time.sleep(.004)
    if record:
        if last_game < duration - 3:
            raise ValueError(f"last visible paddle at {last_game:.1f}s")
        manifest = "".join(f"file '{i:04}.png'\nduration {b-a:.6f}\n"
                           for i,(a,b) in enumerate(zip(times,times[1:]+[duration])))
        (folder / "frames.txt").write_text(manifest)
    text = log.read_text()
    if "FAIL" in text or "PANIC" in text:
        raise ValueError(text[-300:])
    if case != "PLAY":
        if re.findall(r"pause=(\d)", text) != ["1","0","1","0"] or "loops=1" not in text:
            raise ValueError(text[-400:])
    if case == "MUSIC":
        return "pause x2, loop"
    frames = list(map(int,re.findall(r"frame=(\d+)",text)))
    fps = list(map(int,re.findall(r"fps=(\d+)",text)))
    worst = list(map(int,re.findall(r"max_ms=(\d+)",text)))
    if len(frames) < duration * .7 or any(a >= b for a,b in zip(frames,frames[1:])):
        raise ValueError(text[-400:])
    if len(set(positions)) < 3 or any(f"down={k}\n" not in text for k in (1,8,16,32)):
        raise ValueError(f"paddle positions {positions[:20]}, {text[-350:]}")
    if soak:
        loads = re.findall(r"^pressure=(\d+)",text,re.M)
        loops = re.findall(r"^loops=(\d+)",text,re.M)
        if loads != ["1","0","1","0"] or len(loops)<10:
            raise ValueError((loads,loops))
        print(f"SOAK: {len(loops)} loops, two 20s loads, last paddle {last_game:.2f}s")
    return f"{frames[-1]} frames, {min(fps)}-{max(fps)} fps, max {max(worst)} ms, paddle {min(positions)}..{max(positions)}"


def verify_music(path):
    with wave.open(str(path)) as w:
        if (w.getframerate(), w.getnchannels(), w.getsampwidth()) != (48000,2,2):
            raise ValueError(w.getparams())
        raw = w.readframes(w.getnframes())
    samples = memoryview(raw).cast("h")
    left = samples[::2].tobytes()
    source = Path("resources/loop.pcm").read_bytes()
    hits = sum(source[i:i+256] in left for i in range(12000,len(source),48000))
    pauses = list(re.finditer(b"\x00{24000,}", left))
    if hits < 32 or left != samples[1::2].tobytes() or len(pauses) != 2:
        raise ValueError(f"music windows {hits}, length {len(left)/96000:.3f}")
    # 静音段边界可能与源样本的零字节相连。每段先定位，再校验全部内容。
    cursor = 0
    for part in re.split(b"\x00{24000,}", left):
        expected = source * (len(part) // len(source) + 3)
        offset = expected.find(part[:128], cursor, cursor + 136)
        if len(part) < 48000 or offset < 0 or not expected.startswith(part, offset):
            raise ValueError(f"PCM discontinuity near source byte {cursor}")
        cursor = (offset + len(part)) % len(source)
    return f"{len(left)/96000:.2f}s, {hits}/32 music windows"
