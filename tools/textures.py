"""Export the original texture rectangles, including palette selection and UV inset."""
from pathlib import Path
import struct
import zlib

from archive import u32


def chunk(tag, data):
    return (struct.pack(">I", len(data)) + tag + data
            + struct.pack(">I", zlib.crc32(tag + data)))


def rgba(value):
    # GPU discards word zero. 0x8000 is black with the STP bit set.
    if value == 0:
        return bytes(4)
    return bytes([(value >> shift & 31) * 255 // 31 for shift in (0, 5, 10)] + [255])


def export_png(path, data, header, cluts):
    x, y, words, rows, pixels, ident, page, clut, flags, u, v, w, h = header
    mode = (page >> 7) & 3
    w, h = w or 256, h or 256
    if mode not in (0, 1):
        raise ValueError(f"Expected palette for image {ident}")
    multiplier = 4 >> mode
    # TPAGE X is in 64-word units. An 8-bit image on an odd page
    # starts 128 texels from the preceding 256-texel boundary.
    page_x = (page & 15)*64
    left = (u - (x-page_x)*multiplier) % 256
    top = (v - y) % 256
    if left + w > words * multiplier or top + h > rows:
        raise ValueError(f"Invalid VLO rectangle for {ident}: {header}")
    words16 = cluts[clut]
    palette = [rgba(value) for value in words16]
    used = set()
    mask = bytearray((w*h+7)//8)
    scanlines = bytearray()
    for row in range(top, top + h):
        scanlines.append(0)
        offset = pixels + row * words * 2
        for column in range(left, left + w):
            if mode == 0:
                index = data[offset + column // 2] >> ((column % 2) * 4) & 15
            else:
                index = data[offset + column]
            scanlines.extend(palette[index])
            if words16[index] & 0x8000:
                pixel = (row-top)*w + column-left
                mask[pixel//8] |= 1 << (pixel%8)
            used.add(index)
    ihdr = struct.pack(">IIBBBBB", w, h, 8, 6, 0, 0, 0)
    # MR_VRAM.C shortens the primitive UV range for HIT_X/Y, without
    # removing pixels. Keep those edge flags in a private ancillary chunk.
    hit = (flags >> 2) & 3
    edges = chunk(b"lpUV", bytes([hit])) if hit else b""
    # STP is independent of alpha. Store a bit only where the primitive's
    # blend mode applies. PNG editors can drop lpST when pixels change.
    coverage = {words16[i] >> 15 for i in used if words16[i]}
    stp = chunk(b"lpST", mask) if len(coverage)>1 else b""
    path.write_bytes(b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", ihdr) + edges + stp
                     + chunk(b"IDAT", zlib.compress(scanlines)) + chunk(b"IEND", b""))
    return coverage


class Library:
    def __init__(self, archive, output, vlo, folder, payload=None):
        self.root = output / "vram"
        self.folder = Path(folder)
        (self.root / self.folder).mkdir(parents=True, exist_ok=True)
        self.archive = archive
        data = self.data = archive.raw(vlo) if payload is None else payload
        if data[:4] != b"2GRV":
            raise ValueError("Expected PSX VLO")
        self.cluts = {}
        self.stp = {}
        for n in range(u32(data, 12)):
            x, y, w, h, ptr = struct.unpack_from("<4HI", data, u32(data, 16) + n * 12)
            colours = struct.unpack_from(f"<{w*h}H", data, ptr)
            self.cluts[y * 64 + x // 16] = colours
        self.headers = {}
        self.exported = {}
        for n in range(u32(data, 4)):
            hdr = struct.unpack_from("<4HI4H4B", data, u32(data, 8) + n * 24)
            self.headers[hdr[5]] = hdr

    def image(self, ident):
        if ident not in self.exported:
            name = f"img{ident}.png"
            rel = self.folder / name
            self.stp[ident] = export_png(self.root / rel, self.data, self.headers[ident], self.cluts)
            self.exported[ident] = rel.as_posix()
        return self.exported[ident]

    def blend(self, ident):
        # Semi-transparent MAP polygons still draw non-STP texels opaque.
        self.image(ident)
        if self.stp[ident] == {0}:
            return "Opaque"
        mode = (self.headers[ident][6] >> 5) & 3
        return ("Average", "Add", "Subtract", "QuarterAdd")[mode]

    def sequence(self, name, ids, ticks):
        path = self.folder / (name + ".anim")
        rows = [f"{Path(self.image(i)).name},{ticks}\n" for i in ids]
        (self.root / path).write_text("".join(rows), encoding="utf8")
        return path.as_posix()
