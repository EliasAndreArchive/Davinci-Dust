import base64
import json
from pathlib import Path
import struct
import zlib

import numpy as np


here = Path(__file__).resolve().parent
size = 1440
down = 4
side = size // down
count = 132
refs = json.loads((here.parent / "reference.json").read_text())
categories = json.loads((here / "frame_categories.json").read_text())["categories"]
weights = np.array([0.2126, 0.7152, 0.0722], np.float32)
textures = []
with (here / "LightBlackClean.rgbpack").open("rb") as pack:
    assert struct.unpack("<8sIIII", pack.read(24)) == (b"LBDUST2\x00", size, size, count, 4)
    for i in range(count):
        frame = np.frombuffer(pack.read(size * size * 4), np.uint8).reshape(size, size, 4)
        shape = (side, down, side, down)
        reduced = np.empty((side, side, 4), np.uint8)
        reduced[:, :, :3] = (frame[:, :, :3].reshape(*shape, 3).mean(axis=(1, 3)) + 0.5).astype(np.uint8)
        coefficients = weights / (np.asarray(refs[i], np.float32) * 255)
        density = np.maximum(0, 0.988 - np.einsum("ijk,k->ij", frame[:, :, :3], coefficients))
        density = density.reshape(shape)
        mask = frame[:, :, 3].reshape(shape)
        masses = density.sum(axis=(1, 3))
        mask_average = (mask * density).sum(axis=(1, 3)) / np.maximum(masses, 1e-9)
        reduced[:, :, 3] = (np.where(masses > 1e-9, mask_average, mask.mean(axis=(1, 3))) + 0.5).astype(np.uint8)
        textures.append(base64.b64encode(zlib.compress(reduced.tobytes(), 6)).decode("ascii"))

data = {"size": side, "refs": refs, "categories": categories, "textures": textures}
output = here / "preview_data.json"
output.write_text(json.dumps(data, separators=(",", ":")), encoding="ascii")
print(f"Embedded preview images for all {count} sources ({output.stat().st_size / 1e6:.1f} MB).")
