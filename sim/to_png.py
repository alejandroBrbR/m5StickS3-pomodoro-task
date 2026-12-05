"""Convert the renderer's PPM frames to PNGs for the README.

Usage: python sim/to_png.py <ppm_dir> <out_dir>
Each screen is scaled 2x with nearest-neighbor so pixels stay crisp.
"""
import pathlib
import sys

from PIL import Image

SCALE = 2

src, dst = map(pathlib.Path, sys.argv[1:3])
dst.mkdir(parents=True, exist_ok=True)
for ppm in sorted(src.glob("*.ppm")):
    im = Image.open(ppm)
    im = im.resize((im.width * SCALE, im.height * SCALE), Image.NEAREST)
    out = dst / (ppm.stem + ".png")
    im.save(out, optimize=True)
    print(f"wrote {out}")
