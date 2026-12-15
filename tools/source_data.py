"""Development-only reader for the user's separate original index and C tables."""
import re
import struct

from archive import Archive, MAPS


class SourceData(Archive):
    def __init__(self, root):
        merge = root / "merge"
        self.version = "NTSC source project"
        self.mwi = (merge / "FROGPSX.MWI").read_bytes()
        self.data = (merge / "FROGPSX.MWD").read_bytes()
        self.index = list(struct.iter_unpack("<8I", self.mwi))
        tables = (root / "vlo/frogvram.c").read_text("latin1")
        symbols = tables.split("bmp_pointers[] = {")[1].split("};")[0]
        names = [s.strip().removeprefix("&im_") for s in symbols.split(",")]
        self.remap = {name.upper(): list(map(int, re.findall(r"\d+", body)))
                      for name, body in re.findall(
                          r"MR_USHORT txl_(\w+)\[\]\s*=\s*\{([^}]*)\}", tables)}
        flies = (root / "source/ent_gen.c").read_text("latin1")
        arrays = dict(re.findall(r"Pickup_data_(\w+)\[\]\s*=\s*\{([^}]*)\}", flies))
        order = flies.split("Pickup_data[]")[1].split("};")[0]
        self.pickups = []
        for key in re.findall(r"Pickup_data_(\w+)", order):
            block = arrays[key]
            colour, scale = [int(h, 16) for h in re.findall(r"0x[\da-fA-F]+", block)]
            frames = [names.index(s) for s in re.findall(r"&im_(\w+)", block)]
            self.pickups.append((key.removeprefix("gen_"), colour, scale, frames))

    def texture(self, ident, slot):
        return self.remap[MAPS[ident]][slot]
