#!/usr/bin/env python3
"""Generate a POORIA XR marker PNG for a given 24-bit id.

The pattern matches core/xr_marker.c and modules/Marker.pooria exactly:
a black square border around a 5x5 bit grid. Bits 0..23 encode the id
(row-major, top-left first); bit 24 is an even-parity bit. White = 1,
black = 0.

Usage:
    python3 tools/make_marker.py --id 42 --size 512 --out marker-42.png

Only the standard library is used (zlib PNG writer), so this runs in
any Python 3 without Pillow. Print the result at a known physical
size and declare that size in the scene file ("size_m").
"""

import argparse
import struct
import zlib


def pattern_from_id(marker_id: int) -> list[int]:
    bits = [(marker_id >> i) & 1 for i in range(24)]
    parity = 0
    for bit in bits:
        parity ^= bit
    bits.append(parity)
    return bits


def render(marker_id: int, size: int) -> bytes:
    if not 0 <= marker_id < 2**24:
        raise SystemExit(f"id must be in [0, 2^24): got {marker_id}")
    if size < 50 or size % 5 != 0:
        raise SystemExit(f"size must be a multiple of 5 and >= 50: got {size}")
    bits = pattern_from_id(marker_id)
    cell = size // 5
    rows = []
    for y in range(size):
        row = bytearray()
        for x in range(size):
            if x < cell or x >= size - cell or y < cell or y >= size - cell:
                dark = True  # border
            else:
                col = (x - cell) // cell
                row_idx = (y - cell) // cell
                dark = bits[row_idx * 5 + col] == 0
            row.append(0 if dark else 255)
        rows.append(bytes(row))
    return b"".join(b"\x00" + row for row in rows)


def chunk(kind: bytes, data: bytes) -> bytes:
    return (
        struct.pack(">I", len(data))
        + kind
        + data
        + struct.pack(">I", zlib.crc32(kind + data) & 0xFFFFFFFF)
    )


def write_png(path: str, size: int, raw: bytes) -> None:
    ihdr = struct.pack(">IIBBBBB", size, size, 8, 0, 0, 0, 0)  # 8-bit grayscale
    data = (
        b"\x89PNG\r\n\x1a\n"
        + chunk(b"IHDR", ihdr)
        + chunk(b"IDAT", zlib.compress(raw, 9))
        + chunk(b"IEND", b"")
    )
    with open(path, "wb") as f:
        f.write(data)


def main() -> None:
    parser = argparse.ArgumentParser(description="Generate a POORIA XR marker PNG.")
    parser.add_argument("--id", type=int, default=42, help="24-bit marker id")
    parser.add_argument("--size", type=int, default=500, help="PNG size in pixels (multiple of 5)")
    parser.add_argument("--out", default="marker.png", help="output PNG path")
    args = parser.parse_args()
    write_png(args.out, args.size, render(args.id, args.size))
    print(f"wrote {args.out} (id={args.id}, {args.size}x{args.size})")


if __name__ == "__main__":
    main()
