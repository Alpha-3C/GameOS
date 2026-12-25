"""Build the little-endian read-only GPAK v1 image."""
from pathlib import Path
from struct import pack
import re

font=bytes(map(int,re.findall(r"\d+",Path("resources/font.inc").read_text())))
assert len(font)==182
files={"game.gba":Path("cache/game.gba").read_bytes(),
       "loop.pcm":Path("resources/loop.pcm").read_bytes(),
       "font.bin":font,"fps":pack("<I",int(Path("resources/fps.txt").read_text()))}
index=bytearray()
data=bytearray()
for name,blob in files.items():
    data.extend(bytes(-len(data)%4))
    index.extend(pack("<16sII",name.encode(),16+24*len(files)+len(data),len(blob)))
    data.extend(blob)
body=index+data
checksum=2166136261
for byte in body:
    checksum=((checksum^byte)*16777619)&0xffffffff
Path("build/assets.gpak").write_bytes(pack("<4sIII",b"GPAK",1,len(files),checksum)+body)
