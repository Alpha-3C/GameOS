import json,re,sys
from pathlib import Path

def convert(text,path):
    events=[]
    last=stamp=0
    for word in map(int,re.findall(r"^event=(\d+)",text,re.M)):
        tick=word>>8
        stamp+=(tick-last)%(1<<24)
        last=tick
        name=["IRQ","switch","wake","frame"][word>>4&15]
        events.append(dict(name=name,ph="i",s="t",pid=1,tid=word&15,ts=stamp*1000))
    if not events: raise ValueError("empty trace")
    path.write_text(json.dumps({"traceEvents":events}))
    return events

if __name__=="__main__":
    convert(Path(sys.argv[1]).read_text(),Path(sys.argv[2]))
