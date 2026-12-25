"""Mux only QMP frame timestamps and the WAV from the same QEMU run."""
from pathlib import Path
import subprocess
import wave
import sys

root = Path("build/results")
mode=sys.argv[1] if len(sys.argv)>1 else "record"
folder,wav,name={"record":("record","recording.wav","Phase08"),
                 "rescue":("rescue","RESCUE.wav","Phase09-P2")}[mode]
with wave.open(str(root / wav)) as audio:
    seconds = audio.getnframes() / audio.getframerate()
if mode=="record" and not 64 <= seconds <= 66:
    raise ValueError(f"unexpected audio duration {seconds}")
subprocess.run([
    "ffmpeg", "-v", "error", "-y", "-f", "concat", "-safe", "0",
    "-i", str(root / folder / "frames.txt"), "-i", str(root / wav),
    "-vf", "fps=30,scale=960:640:flags=neighbor", "-c:v", "libx264",
    "-pix_fmt", "yuv420p", "-crf", "16", "-preset", "veryfast",
    "-c:a", "aac", "-b:a", "192k", "-movflags", "+faststart",
    str(root / (name+".mp4"))
], check=True)
