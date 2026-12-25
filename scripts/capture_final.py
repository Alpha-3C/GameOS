"""Capture the real LIVE image, its WAV back end, timed inputs and serial events.
Inside gameos-dev after make all: python3 scripts/capture_final.py
No input is injected into a normal interactive run.
"""
import time, json, tempfile, socket, subprocess, wave, shutil
from pathlib import Path
from PIL import Image
from probes import command, key

dest=Path("build/final").resolve()
dest.mkdir(exist_ok=True,parents=True)
wav=dest/"device.wav"
keys=[
(4,"ret"), *[(i,"z") for i in range(5,19)], (22,"m"),(25,"m"),
(29,"f5"),(34,"f9"),(39,"r",1.56),(45,"f1"),(49,"f3"),(53,"f2"),
(57,"f2"),(61,"f3"),(63,"f4"),(66,"f1"),(68,"esc"),(69,"down"),
(70,"down"),(71,"down"),(72,"down"),(74,"esc"),(77,"f11"),
(82,"f6"),(86,"ret"),(87,"z"),(88,"z"),(89,"z"),(90,"z"),(91,"z"),
(92,"z"),(93,"z"),(94,"z"),(95,"z"),(96,"z"),(97,"z"),(98,"z"),
(102,"f7"),(104,"f8"),(131,"esc"),(132,"up"),(134,"ret"),(136,"esc")]
length=138
with tempfile.TemporaryDirectory() as td:
    root=Path(td)
    uart=root/"uart.log"
    ppm=root/"screen.ppm"
    qmp=str(root/"qmp")
    cmd=["qemu-system-arm","-M","vexpress-a9,audiodev=out","-cpu","cortex-a9","-m","128M",
         "-smp","1","-accel","tcg","-nic","none","-device","loader,file=build/LIVE.elf,cpu-num=0",
         "-audiodev",f"wav,id=out,path={wav},out.frequency=48000","-display","none","-monitor","none",
         "-serial",f"file:{uart}","-qmp",f"unix:{qmp},server=on,wait=off"]
    version=subprocess.check_output(["qemu-system-arm","--version"],text=True).splitlines()[0]
    events=[]
    proc=subprocess.Popen(cmd)
    try:
        deadline=time.monotonic()+25
        while not uart.exists() or "PLAY: ready" not in uart.read_text():
            if time.monotonic()>deadline: raise RuntimeError("boot failed")
            time.sleep(.01)
        t0=time.monotonic()
        with socket.socket(socket.AF_UNIX) as s:
            s.connect(qmp)
            channel=s.makefile("rwb",buffering=0)
            channel.readline()
            command(channel,"qmp_capabilities")
            seen=0
            held=set()
            while (t:=time.monotonic()-t0)<length:
                command(channel,"screendump",filename=str(ppm))
                im=Image.open(ppm).convert("RGB")
                wanted={k for when,k,*duration in keys if when<=t<when+(duration or [.16])[0]}
                if t<68 or 74<t<77 or 82<t<102:
                    xs=[x for x in range(480) if im.getpixel((x,298))==(0,255,255)]
                    ball=im.tobytes().find(bytes(6)+b"\xff"*36+bytes(6),480*3*32)
                    if xs and ball>=0:
                        dx=ball//3%480+8-(min(xs)+28)
                        if abs(dx)>6: wanted.add("left" if dx<0 else "right")
                for k in held-wanted: key(channel,k,False)
                for k in wanted-held: key(channel,k,True)
                held=wanted
                lines=uart.read_text().splitlines()
                events.append([round(t,4),sorted(held),lines[seen:]])
                seen=len(lines)
                im.save(dest/f"{len(events):05}.png",compress_level=1)
                if len(events)%180==0: print(round(t,2),lines[-4:],flush=True)
                time.sleep(max(.001,t0+t+1/20-time.monotonic()))
            command(channel,"quit")
        proc.wait(timeout=5)
    finally:
        if proc.poll() is None: proc.kill()
        shutil.copy(uart,dest/"uart.log")
    with wave.open(str(wav)) as f:
        seconds=f.getnframes()/f.getframerate()
    print(version,"seconds",seconds,len(events),"frames")
    (dest/"capture.json").write_text(json.dumps(dict(command=cmd,version=version,events=events,length=seconds)))
    assert abs(seconds-length)<1.5
    assert not any(x in uart.read_text() for x in ("FAIL:","PANIC"))
for case in ("SYNC","FS-004","PRESENT-001","PRESENT-002","PACE-001","MENU-003"):
    t0=time.monotonic()
    p=subprocess.run(["make","test","CASE="+case],stdout=subprocess.PIPE,stderr=subprocess.STDOUT,text=True)
    duration=time.monotonic()-t0
    print(case,round(duration,2),p.stdout[-200:],flush=True)
    (dest/(case+".txt")).write_text(p.stdout)
    p.check_returncode()
