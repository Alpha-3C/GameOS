"""Encode only captured QMP frames. Slow the two colour trials for inspection."""
from pathlib import Path
import subprocess

root=Path("build/results")
manifest=root/"performance.txt"
lines=[]
for case,slow in [("PRESENT-001",4),("PRESENT-002",4),("PACE-001",1)]:
    for line in (root/case/"frames.txt").read_text().splitlines():
        if line.startswith("file "):
            lines.append(line.replace("file '",f"file '{case}/"))
        else:
            delay=float(line.split()[1])
            lines.append(f"duration {max(delay,.01)*slow:.6f}")
manifest.write_text("\n".join(lines)+"\n")
subprocess.run(["ffmpeg","-v","error","-y","-f","concat","-safe","0","-i",str(manifest),
                "-vf","fps=30,scale=960:640:flags=neighbor","-pix_fmt","yuv420p",
                "-c:v","libx264","-crf","16","-preset","veryfast","-movflags","+faststart",
                str(root/"Phase09-P3.mp4")],check=True)
