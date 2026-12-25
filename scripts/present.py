"""Capture the same slow two-stage redraw under both display policies."""
from PIL import Image
from pathlib import Path
import time

def measure(case,command,channel,tmp,out,log):
    folder=out/case
    folder.mkdir(exist_ok=True)
    mixed=0
    seen=set()
    times=[]
    start=time.monotonic()
    pacing=case=="PACE-001"
    for i in range(200 if pacing else 100):
        p=Path(tmp)/"panel.ppm"
        command(channel,"screendump",filename=str(p))
        times.append(time.monotonic()-start)
        with Image.open(p) as im:
            im.save(folder/f"{i:04}.png",compress_level=1)
            a,b=im.getpixel((35,60)),im.getpixel((35,260))
        mixed+=a!=b
        seen.update((a,b))
        if pacing and 'PACE done' in log.read_text(): break
        time.sleep(.04 if pacing else .028)
    manifest="".join(f"file '{i:04}.png'\nduration {b-a:.6f}\n"
                     for i,(a,b) in enumerate(zip(times,times[1:]+[time.monotonic()-start])))
    (folder/"frames.txt").write_text(manifest)
    if pacing:
        if "PACE done" not in log.read_text(): raise ValueError(log.read_text())
        return "busy/sleep, invalid rates and catch-up"
    if len(seen)!=2 or (mixed==0)!=(case=="PRESENT-002"):
        raise ValueError((case,seen,mixed))
    return f"{mixed}/100 partial frames"
