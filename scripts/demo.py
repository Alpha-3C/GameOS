"""Record PL111 frames and feed only PS/2 inputs. Audio is captured by probes.py."""
from pathlib import Path
import time
from PIL import Image


def record(channel,log,out,tmp,command,key):
    folder=out/"rescue"
    folder.mkdir(exist_ok=True)
    path=Path(tmp)/"lcd.ppm"
    timestamps=[]
    held=set()
    def update(desired):
        for k in held-desired:
            key(channel,k,False)
        for k in desired-held:
            key(channel,k,True)
        held.clear()
        held.update(desired)
    start=time.monotonic()
    ball_start=miss=release=0
    lives=None
    recovered=False
    while (t:=time.monotonic()-start)<42:
        command(channel,"screendump",filename=str(path))
        im=Image.open(path).convert("RGB")
        timestamps.append(t)
        im.save(folder/f"{len(timestamps):04}.png",compress_level=1)
        desired=set()
        if 4<t<4.2:
            desired.add("ret")
        if 5<t<19 and t%1<.2:
            desired.add("z")
        xs=[x for x in range(480) if im.getpixel((x,298))==(0,255,255)]
        ball=im.tobytes().find(bytes(6)+b"\xff"*36+bytes(6),480*3*32)
        numeral=im.crop((436,12,458,32)).tobytes()
        if xs and ball>=0 and not ball_start:
            ball_start=t
            lives=numeral
        if ball_start:
            if not miss:
                desired.add("right")
                if xs and t-ball_start>1 and numeral!=lives:
                    miss=t
                    im.save(out/"miss.png")
            elif not release:
                if t-miss>.55:
                    desired.add("r")
                if log.read_text().count("rewound=")>=12:
                    release=t
            else:
                if t-release<4 and (t-release)%1<.2:
                    desired.add("z")
                if xs and numeral==lives and ball>=0 and ball//(480*3)>210:
                    recovered=True
                if xs and ball>=0:
                    dx=ball//3%480+8-(min(xs)+28)
                    if abs(dx)>5:
                        desired.add("left" if dx<0 else "right")
                if 4<t-release<4.22: desired.add("f5")
                if 6<t-release<6.22: desired.add("f9")
                if t-release>8: break
        update(desired)
        time.sleep(max(.001,start+t+1/18-time.monotonic()))
    update(set())
    text=log.read_text()
    if not recovered or not release or "LOADED" not in text or "SAVED" not in text or "FAIL" in text:
        raise ValueError((ball_start,miss,release,text[-300:]))
    lines="".join(f"file '{i:04}.png'\nduration {b-a:.6f}\n"
                  for i,(a,b) in enumerate(zip(timestamps,timestamps[1:]+[t+.05]),1))
    (folder/"frames.txt").write_text(lines)
    return f"ball {ball_start:.2f}, missed {miss:.2f}, released {release:.2f}, {t:.2f}s"
