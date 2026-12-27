"""Builds gameboost.ico from gameboost-icon.png and embeds it as GameBoost.exe's app icon.

Usage: python embed_icon.py [path\\to\\GameBoost.exe]
Run after `blood build --release -o GameBoost.exe` because the linker does not carry a .res file.
"""

import ctypes
import math
import struct
import sys
from ctypes import wintypes
from pathlib import Path

from PIL import Image

ROOT = Path(__file__).resolve().parent
ICON_PNG = ROOT / "gameboost-icon.png"
ICON_ICO = ROOT / "gameboost.ico"
SIZES = [16, 20, 24, 32, 40, 48, 64, 128, 256]


def square_icon(src: bytes, sw: int, sh: int, size: int) -> bytes:
    pad = (size + 15) // 16 if size >= 32 else 1
    box = size - 2 * pad
    dw = max(1, min(box, int(box * sw / sh + 0.5)))
    dh = box
    dx0 = (size - dw) * 0.5
    dy0 = (size - dh) * 0.5
    out = bytearray(size * size * 4)
    for y in range(size):
        for x in range(size):
            ix0, iy0 = max(x, dx0), max(y, dy0)
            ix1, iy1 = min(x + 1, dx0 + dw), min(y + 1, dy0 + dh)
            if ix1 <= ix0 or iy1 <= iy0:
                continue
            sx0, sy0 = (ix0 - dx0) * sw / dw, (iy0 - dy0) * sh / dh
            sx1, sy1 = (ix1 - dx0) * sw / dw, (iy1 - dy0) * sh / dh
            sum_a = sum_r = sum_g = sum_b = area_sum = 0.0
            for py in range(max(0, math.floor(sy0)), min(sh, math.ceil(sy1))):
                wy = min(sy1, py + 1) - max(sy0, py)
                if wy <= 0:
                    continue
                for px in range(max(0, math.floor(sx0)), min(sw, math.ceil(sx1))):
                    wx = min(sx1, px + 1) - max(sx0, px)
                    if wx <= 0:
                        continue
                    w = wx * wy
                    i = (py * sw + px) * 4
                    a = src[i + 3] / 255.0
                    sum_a += a * w
                    sum_r += src[i] * a * w
                    sum_g += src[i + 1] * a * w
                    sum_b += src[i + 2] * a * w
                    area_sum += w
            if area_sum <= 0 or sum_a <= 0:
                continue
            a = sum_a / area_sum
            di = (y * size + x) * 4
            out[di] = min(255, int((sum_r / sum_a) + 0.5))
            out[di + 1] = min(255, int((sum_g / sum_a) + 0.5))
            out[di + 2] = min(255, int((sum_b / sum_a) + 0.5))
            out[di + 3] = max(1, min(255, int(a * 255 + 0.5)))
    return bytes(out)


def bmp_entry(rgba: bytes, size: int) -> bytes:
    header = struct.pack("<IiiHHIIiiII", 40, size, size * 2, 1, 32, 0, 0, 0, 0, 0, 0)
    xor = bytearray()
    for y in range(size - 1, -1, -1):
        row = rgba[y * size * 4:(y + 1) * size * 4]
        for x in range(size):
            r, g, b, a = row[x * 4:x * 4 + 4]
            xor += bytes((b, g, r, a))
    row_bytes = ((size + 31) // 32) * 4
    mask = bytearray(row_bytes * size)
    for y in range(size):
        for x in range(size):
            if rgba[(y * size + x) * 4 + 3] == 0:
                mask[(size - 1 - y) * row_bytes + x // 8] |= 0x80 >> (x % 8)
    return header + bytes(xor) + bytes(mask)


def write_ico() -> None:
    image = Image.open(ICON_PNG).convert("RGBA")
    src = image.tobytes()
    sw, sh = image.size
    entries = []
    images = []
    offset = 6 + 16 * len(SIZES)
    for size in SIZES:
        data = bmp_entry(square_icon(src, sw, sh, size), size)
        entries.append(struct.pack("<BBBBHHII", size & 0xFF, size & 0xFF, 0, 0, 1, 32, len(data), offset))
        images.append(data)
        offset += len(data)
    ICON_ICO.write_bytes(struct.pack("<HHH", 0, 1, len(SIZES)) + b"".join(entries) + b"".join(images))


def inject_icon(exe: Path) -> None:
    images = []
    blob = ICON_ICO.read_bytes()
    count = struct.unpack_from("<H", blob, 4)[0]
    for i in range(count):
        width, height, _, _, _, _, size, pos = struct.unpack_from("<BBBBHHII", blob, 6 + 16 * i)
        images.append((width, height, size, blob[pos:pos + size], i + 1))

    k32 = ctypes.WinDLL("kernel32", use_last_error=True)
    k32.BeginUpdateResourceW.argtypes = [wintypes.LPCWSTR, wintypes.BOOL]
    k32.BeginUpdateResourceW.restype = wintypes.HANDLE
    k32.UpdateResourceW.argtypes = [wintypes.HANDLE, ctypes.c_void_p, ctypes.c_void_p, wintypes.WORD, ctypes.c_char_p, wintypes.DWORD]
    k32.UpdateResourceW.restype = wintypes.BOOL
    k32.EndUpdateResourceW.argtypes = [wintypes.HANDLE, wintypes.BOOL]
    k32.EndUpdateResourceW.restype = wintypes.BOOL

    lang = 0x0409
    handle = k32.BeginUpdateResourceW(str(exe), False)
    if not handle:
        raise ctypes.WinError(ctypes.get_last_error())
    ok = True
    try:
        for width, height, size, data, res_id in images:
            if not k32.UpdateResourceW(handle, ctypes.c_void_p(3), ctypes.c_void_p(res_id), lang, data, len(data)):
                ok = False
                raise ctypes.WinError(ctypes.get_last_error())
        group = struct.pack("<HHH", 0, 1, len(images))
        for width, height, size, _, res_id in images:
            group += struct.pack("<BBBBHHIH", width, height, 0, 0, 1, 32, size, res_id)
        if not k32.UpdateResourceW(handle, ctypes.c_void_p(14), ctypes.c_void_p(1), lang, group, len(group)):
            ok = False
            raise ctypes.WinError(ctypes.get_last_error())
    finally:
        if not k32.EndUpdateResourceW(handle, not ok):
            if ok:
                raise ctypes.WinError(ctypes.get_last_error())


def main() -> int:
    exe = Path(sys.argv[1]) if len(sys.argv) > 1 else ROOT / "GameBoost.exe"
    write_ico()
    inject_icon(exe)
    print(f"wrote {ICON_ICO.name} ({', '.join(str(s) for s in SIZES)}) and embedded the icon in {exe.name}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
