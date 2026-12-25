import time
import re

def check(case, channel, log, out, tmp, command, key):
    def tap(name):
        key(channel,name,True)
        time.sleep(.065)
        key(channel,name,False)
        time.sleep(.09)

    def wait(marker, count=1, timeout=8):
        end=time.monotonic()+timeout
        while time.monotonic()<end:
            text=log.read_text()
            if "FAIL" in text or "PANIC" in text:
                raise ValueError(text[-300:])
            if text.count(marker)>=count:
                return text
            time.sleep(.035)
        raise ValueError((marker,log.read_text()[-350:]))

    if case.startswith("MENU-"):
        def values(label):
            return [int(x) for x in re.findall("^"+label+r"=(\d+)",log.read_text(),re.M)]
        def enter_item(index):
            for _ in range(index):
                tap("down")
            tap("ret")
        wait("frame=")
        if case=="MENU-001":
            from PIL import Image
            tap("esc")
            wait("menu_open=")
            def capture():
                path=tmp+"/menu.ppm"
                command(channel,"screendump",filename=path)
                return Image.open(path).convert("RGB")
            im=capture()
            im.save(out/"MENU-001.png")
            time.sleep(1.1)
            if im.getpixel((105,80))!=(85,237,195) or im.tobytes()!=capture().tobytes():
                raise ValueError("menu not stable")
            enter_item(2)
            wait("SAVED")
            tap("esc")
            wait("menu_closed=")
            if values("menu_open")!=values("menu_closed"):
                raise ValueError("emulation advanced during pause")
            tap("f6")
            wait("TAPE record")
            tap("f11")
            wait("TAPE stop")
            wait("restarted=0")
            tap("esc")
            enter_item(3)
            wait("LOADED")
            for label in ("slot_frame","slot_image"):
                a=values(label)
                if len(a)!=2 or a[0]!=a[1]: raise ValueError(a)
            tap("esc")
            wait("menu_closed=",2)
            tap("esc")
            enter_item(1)
            wait("restarted=0",2)
            tap("right")
            wait("up=16")
            wait("frame=",len(values("frame"))+1)
            return "frozen frame, save/load, tape stop, F11 and menu restart"
        if case=="MENU-002":
            tap("f5")
            wait("SAVED")
            tap("esc")
            tap("up")
            tap("up")
            tap("ret")
            wait("pause=1")
            tap("ret")
            wait("pause=0")
            tap("f12")
            wait("PLAY: ready",2,15)
            tap("f9")
            wait("EMPTY SLOT")
            wait("frame=",len(values("frame"))+1)
            if log.read_text().count("BOOT: BSS zero")!=2: raise ValueError("boot count")
            return "music off/on, board reset, BSS and save cleared"
        tap("esc")
        tap("up")
        tap("ret")
        wait("MENU confirm")
        tap("esc")
        tap("ret")
        wait("MENU confirm",2)
        key(channel,"ret",True)
        wait("SYSTEM shutdown")
        return "exit cancelled, confirmed, guest shutdown"

    if case.startswith("REWIND"):
        def values(label):
            return [int(x) for x in re.findall("^"+label+r"=(\d+)\n",log.read_text(),re.M)]
        if case=="REWIND-001":
            tap("f6")
            tap("f7")
            key(channel,"r",True)
            wait("OLDEST")
            key(channel,"r",False)
            wait("remaining=0")
            wait("frame=")
            return "empty history, resumed"
        if case=="REWIND-002":
            wait("overwrite=",timeout=14)
            key(channel,"r",True)
            wait("OLDEST")
            key(channel,"r",False)
            wait("remaining=0")
            capacity=values("history_capacity")[0]
            frames=values("rewound")
            if (values("history")!=[capacity] or len(frames)<capacity-1 or min(frames)<=15
                or any(a-b!=15 for a,b in zip(frames,frames[1:]))):
                raise ValueError(frames)
            return f"{capacity} slots, oldest retained frame {frames[-1]}"
        wait("frame=",3)
        key(channel,"r",True)
        wait("rewound=",6)
        key(channel,"r",False)
        wait("branch=")
        first=values("branch")[0]
        kept=values("remaining")[0]
        tap("right")
        wait("up=16")
        time.sleep(.55)
        n=len(values("rewound"))
        key(channel,"r",True)
        wait("rewound=",n+1)
        key(channel,"r",False)
        wait("remaining=",2)
        if not (values("rewound")[n]>first and kept<values("history")[1]<values("history")[0]):
            raise ValueError(log.read_text()[-500:])
        return f"branch {first}, new snapshot {values('rewound')[n]}"
    if case.startswith("SAVE"):
        if case=="SAVE-002":
            wait("SAVE rejected corrupt")
            tap("f9")
            wait("EMPTY SLOT")
            wait("frame=")
            return "empty, ROM, version, size, payload rejected"
        if case=="SAVE-003":
            tap("f6")
            tap("f9")
            wait("TAPE BUSY")
            tap("f7")
        else:
            wait("frame=",4,10)
            tap("ret")
            for j in range(5,14):
                wait("frame=",j)
                tap("z")
        for i in range(3 if case=="SAVE-003" else 1):
            tap("f5")
            wait("follow=",2*i+1)
            tap("right")
            time.sleep(.65)
            tap("f9")
            text=wait("follow=",2*i+2)
            for field in ("slot_frame","slot_image","follow"):
                values=re.findall(r"^"+field+r"=(\d+)\n",text,re.M)
                if len(values)!=2*i+2 or values[-1]!=values[-2]:
                    raise ValueError((field,values))
        return f"{i+1} exact restores and 10-frame checks"
    if case in ("REPLAY-001","COMPARE"):
        joint=case=="COMPARE"
        tap("f8")
        wait("TAPE rejected")
        tap("f6")
        wait("TAPE record")
        if joint:
            wait("checkpoint=240",timeout=15)
            tap("ret")
            for j in range(5,17):
                wait(f"checkpoint={j*60}",timeout=10)
                tap("z")
                if j>=11: tap("right" if j%2 else "left")
        else:
            tap("right")
            wait("checkpoint=120")
        tap("f7")
        text=wait("TAPE stop")
        reference=re.findall(r"pixels=(\d+)",text)
        n=int(re.search(r"recorded=(\d+)",text)[1])
        if not reference or not re.search("changes=[1-9]",text): raise ValueError(text[-300:])
        if joint:
            tap("f3")
            wait("pressure=1")
            tap("f1")
            wait("hud=1")
        for i in range(3 if joint else 2):
            if joint and i: tap("f2")
            tap("f8")
            wait("TAPE play",i+1)
            tap("left")
            text=wait("TAPE end",i+1,90)
            part=text.split("TAPE play")[-1]
            if (re.findall(r"pixels=(\d+)",part)!=reference or "first_diff=0" not in part
                or f"samples={n}\n" not in part or f"mode={i if joint else 0}\n" not in part):
                raise ValueError(part[-450:])
        if joint:
            tap("f4")
            text=wait("TRACE END")
            tap("f3")
            wait("pressure=0")
            from tracejson import convert
            convert(text,out/"COMPARE.json")
        else:
            tap("f8")
            tap("f7")
            wait("TAPE stop",2)
        return f"{n} frames, {len(reference)} matching checkpoints per pass"
    if case=="SCHED-003":
        tap("f3")
        wait("pressure=1")
        for i in range(3):
            time.sleep(2)
            tap("f2" if i<2 else "f3")
        wait("pressure=0")
        tap("right")
        text=wait("up=16")
        rows=re.findall(r"mode=(\d+)\nsamples=(\d+)\np99=(\d+)\nempty=(\d+)\ndelay=(\d+)",text)[-3:]
        if [r[0] for r in rows]!=list("012") or any(int(r[1])<20 or int(r[4])>16 for r in rows):
            raise ValueError(rows)
        wait("frame=",text.count("frame=")+1)
        return str(rows)
    if case.startswith("PROF"):
        from tracejson import convert
        import json
        if case=="PROF-004":
            tap("f10")
            text=wait("trace_on_us=")
            us=list(map(int,re.findall(r"trace_\w+_us=(\d+)",text)))
            if len(us)!=2 or not all(us): raise ValueError(us)
            return f"10000 calls off/on us {us}"
        tap("f1")
        wait("hud=1")
        time.sleep(.8)
        if case=="PROF-001":
            from PIL import Image
            path=tmp+"/hud.ppm"
            command(channel,"screendump",filename=path)
            im=Image.open(path)
            im.save(out/"hud.png")
            if im.getpixel((6,6))!=(14,23,41): raise ValueError("HUD")
            for _ in range(4):
                time.sleep(.05)
                command(channel,"screendump",filename=path)
                if Image.open(path).getpixel((6,6))!=(14,23,41): raise ValueError("HUD flicker")
            tap("f1")
            wait("hud=0")
            return "overlay toggled"
        tap("f4")
        text=wait("TRACE END")
        def values(k): return list(map(int,re.findall("^"+k+r"=(\d+)",text,re.M)))
        ticks=values("ticks")[0]
        switches=values("switches")[0]
        if sum(values("cpu"))!=ticks or not 0<switches<=ticks: raise ValueError(text[:240])
        if values("lost")[0]==0 or len(values("event"))!=512: raise ValueError("overflow")
        path=out/(case+".json")
        events=convert(text,path)
        if json.loads(path.read_text())["traceEvents"]!=events or len(set(e["name"] for e in events))!=4:
            raise ValueError("timeline")
        return f"{ticks} ticks, {switches} switches, overwritten {values('lost')[0]}"
    raise ValueError(case)
