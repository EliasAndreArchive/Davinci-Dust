from pathlib import Path
import shutil
import struct
import subprocess


here = Path(__file__).resolve().parent
dest = here / "LightBlack.rgbpack"
width = height = 1440
count = 132
header = struct.pack("<8sIIII", b"LBDUST1\x00", width, height, count, 3)
with dest.open("wb") as stream:
    stream.write(header)
    stream.flush()
    subprocess.run([shutil.which("ffmpeg"), "-v", "error", "-nostdin", "-i",
                    str(here / "assets" / "LightBlack%04d.png"), "-f", "rawvideo", "-pix_fmt", "rgb24",
                    "pipe:1"], stdout=stream, check=True)
assert dest.stat().st_size == len(header) + width * height * count * 3
print(f"Packed {count} RGB textures ({dest.stat().st_size / 1e6:.0f} MB installed).")
