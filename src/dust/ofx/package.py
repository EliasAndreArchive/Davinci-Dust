import json
import os
from pathlib import Path
import shutil
import struct
import sys
from zipfile import ZIP_DEFLATED, ZIP_STORED, ZipFile


here = Path(__file__).resolve().parent
outputs = here.parents[2] / "outputs"
bundle = Path("LightBlackDustShuffle.ofx.bundle")
build = here / "build"
binary = bundle / "Contents" / "Win64" / "LightBlackDustShuffle.ofx"
resource = bundle / "Contents" / "Resources" / "LightBlackClean.rgbpack"
pack = here / resource.name
assert pack.stat().st_size == 24 + 132 * 1440 * 1440 * 4
with pack.open("rb") as stream:
    assert struct.unpack("<8sIIII", stream.read(24)) == (b"LBDUST2\x00", 1440, 1440, 132, 4)
target = build / resource
target.parent.mkdir(parents=True, exist_ok=True)
if target.exists() and not target.samefile(pack) and target.stat().st_mtime_ns != pack.stat().st_mtime_ns:
    target.unlink()
if not target.exists():
    try:
        os.link(pack, target)
    except OSError:
        shutil.copy2(pack, target)

if "--stage" in sys.argv:
    raise SystemExit(0)

readme = r"""LIGHTBLACK DUST SHUFFLE
OpenFX effect for DaVinci Resolve / Windows x64 / v1.2

INSTALL

1. Quit Resolve and extract the ZIP.
2. Copy the entire LightBlackDustShuffle.ofx.bundle folder into:
   C:\Program Files\Common Files\OFX\Plugins
   Create the Plugins folder if needed. Windows may ask for administrator
   permission. Keep the Contents folder and its Resources together.
   If upgrading, replace the old bundle with this one to install the
   packed textures as well as the updated effect. The packed textures
   and cleanup masks occupy about 1.1 GB after extraction.
3. Relaunch Resolve. On the Edit page, find LightBlack Dust Shuffle in
   Effects Library > Open FX, drag it onto a clip, then adjust it in
   Inspector > Effects. You can also apply it to a node on the Color page.

The effect reads its packed RGB frames directly and caches recently
used OpenCL textures. It uses the multithreaded CPU path when Resolve
provides CPU images.

FINE DUST CLEANUP

Start around 0.65 to fade fine texture while keeping longer scratches and
larger marks. The masks are precomputed, and zero preserves the v1.1
appearance. Use the companion HTML to compare layers. The HTML can also
open Contents\Resources\LightBlackClean.rgbpack from this bundle for
inspection of the native-resolution textures and masks.

"""
category_info = json.loads((here / "frame_categories.json").read_text(encoding="utf-8"))["categories"]
filters = """CATEGORY WEIGHTS

Use one slider per category. The effect divides each weight by the sum
of the weights to determine its share. For example, Light Dust at 80,
Strong Stains at 20, and the other sliders at 0 gives about 80 percent
Light Dust and 20 percent Strong Stains. Set a category to zero to
exclude it. Set all weights to zero to bypass the effect.

The defaults match the number of source frames per category and keep
the original shuffle. Gain and Mix still control how visible the marks
are. Each category shuffles its own source frames as it is drawn.

Frames are grouped by their dominant visible mark. Some also contain
ordinary dust or faint lines.

"""
for category in category_info:
    filters += f'{category["label"]} ({len(category["frames"])} frames)\n  {category["description"]}\n'
filters += "\n"
controls = (here.parent / "README.txt").read_text(encoding="utf-8").split("CONTROLS\n", 1)[1]
controls = controls.replace("color EXR sequence", "packed RGB texture set")
sdk = Path(r"C:\ProgramData\Blackmagic Design\DaVinci Resolve\Support\Developer\OpenFX")
license_code = (sdk / "Support/Library/ofxsImageEffect.cpp").read_text(encoding="utf-8-sig")
license_text = license_code.split("/*", 1)[1].split("*/", 1)[0].strip()
notice = "OpenFX plug-in API and support library\nCopyright OpenFX and contributors to the OpenFX project.\n\n"

with ZipFile(outputs / "LightBlack Dust Shuffle OFX v1.2 - Windows x64.zip", "w", ZIP_STORED) as archive:
    archive.write(build / binary, binary.as_posix())
    archive.writestr("README.txt", readme + filters + "CONTROLS\n" + controls)
    archive.writestr("THIRD-PARTY.txt", notice + license_text + "\n")
    archive.write(pack, resource.as_posix(), compress_type=ZIP_DEFLATED, compresslevel=3)
