"""Extract the existing RevPad PNG artwork for the GTK app and desktop launcher."""
from pathlib import Path
import struct
import sys

source = Path(sys.argv[1]).read_bytes()
destination = Path(sys.argv[2])
destination.mkdir(parents=True, exist_ok=True)
reserved, kind, count = struct.unpack_from("<HHH", source)
if reserved or kind != 1:
    raise ValueError("Invalid RevPad icon")

for index in range(count):
    width, height, _, _, _, _, length, offset = struct.unpack_from("<BBBBHHII", source, 6 + 16 * index)
    png = source[offset:offset + length]
    if width == height and png.startswith(b"\x89PNG\r\n\x1a\n"):
        (destination / f"{width or 256}.png").write_bytes(png)

data = (destination / "128.png").read_bytes()
with (destination / "Icon.inc").open("w") as header:
    print("constexpr unsigned char iconPng[] = {", file=header)
    for offset in range(0, len(data), 24):
        print("    " + ", ".join(str(byte) for byte in data[offset:offset+24]) + ",", file=header)
    print("};", file=header)
