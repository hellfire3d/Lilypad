"""Read PSX resource tables as data. Only explicitly recognized layouts are accepted."""
import struct
import zlib


def u16(data, offset):
    return struct.unpack_from("<H", data, offset)[0]


def u32(data, offset):
    return struct.unpack_from("<I", data, offset)[0]


# US Build 71 checksum and file offsets from FrogLord's psx-retail-usa.cfg.
EXE_CRC32 = 1166491607
INDEX, BOOKS, IMAGES, PICKUPS_TABLE = 0x86FA0, 0x8E938, 0x83E00, 0x92A68
MAPS = dict(enumerate("""
CAV1 CAV3 CAV4 DES1 DES2 DES3 DES4 DES5 FOR1 FOR2 JUN1 JUN2
ORG1 ORG2 ORG3 ORG4 ORG5 SWP1 SWP2 SWP3 SWP4 SWP5 SKY1 SKY2 SKY3 SKY4
SKY_LAND SUB1 SUB2 SUB3 SUB4 SUB5 VOL1 VOL2 VOL3 FORM JUNM ORGM SUBM VOLM
""".split(), 510))
del MAPS[536]  # SKY_LAND is a background with its own layout.
THEMES = "CAV DES FOR JUN ORG ARN SWP SKY SUB VOL".split()
VLOS = {0: "FIXE", **dict(enumerate(THEMES, 495)),
        **dict(enumerate("FORM JUNM ORGM SUBM VOLM".split(), 505))}
PICKUPS = """fly_10 fly_25 fly_50 fly_100 fly_200 fly_500 fly_1000 fly_5000
glow_worm fat_fire_fly fly_min fly_med fly_max black_fly black_time
extra_life super_tongue quick_jump auto_hop""".split()


class Archive:
    def __init__(self, mwd, exe):
        if not 2048 <= exe.stat().st_size <= 4*1024*1024:
            raise ValueError("Choose a PlayStation executable such as SLUS_005.06.")
        program = exe.read_bytes()
        if not program.startswith(b"PS-X EXE"):
            raise ValueError("Expected a PS-X EXE file. Windows executables cannot be used.")
        if zlib.crc32(program) != EXE_CRC32:
            raise ValueError("Executable checksum mismatch. Select the original US Build 71 PSX executable.")
        if not 2048 <= mwd.stat().st_size <= 128*1024*1024:
            raise ValueError("Invalid Frogger MWD size.")
        self.data = mwd.read_bytes()
        if not self.data.startswith(b"DAWM"):
            raise ValueError("The selected file is not a Frogger MWD archive.")
        if len(program) < PICKUPS_TABLE + 76 or u32(program, BOOKS) != 510 or u32(program, BOOKS + 960) != 537:
            raise ValueError("Unsupported PSX version. Use the matching US Build 71 files.")
        self.version = "US Build 71"
        self.mwi = program[INDEX:INDEX+574*32]
        self.index = list(struct.iter_unpack("<8I", self.mwi))
        self.base = u32(program, 24) - 2048
        self.program = program
        self.books = {}
        for slot in range(60):
            addr = BOOKS + slot*20
            ident = u32(program, addr)
            if ident in MAPS and ident not in self.books:
                self.books[ident] = (self.pointer(addr+4), u32(program, addr+8))
        if self.books.keys() != MAPS.keys():
            raise ValueError("Incomplete map table in executable.")
        for ident in MAPS:
            block = self.raw(ident)
            if block[:4] != b"FROG" or u32(block, 76) >= len(block):
                raise ValueError(f"MWD and executable do not match at {MAPS[ident]}.")
        for ident in VLOS:
            if ident != 500 and self.raw(ident)[:4] != b"2GRV":
                raise ValueError(f"Missing {VLOS[ident]} texture data. Check the file pair.")
        image_ids = {u32(program, IMAGES+i*4): i for i in range(1831)}
        self.pickups = []
        for slot, name in enumerate(PICKUPS):
            pos = self.pointer(PICKUPS_TABLE + slot*4)
            colour, scale = struct.unpack_from("<II", program, pos)
            frames = []
            for i in range(32):
                address = u32(program, pos + 8 + 4*i)
                if not address:
                    break
                if address not in image_ids:
                    raise ValueError(f"Unrecognized pickup frames for {name}.")
                frames.append(image_ids[address])
            if not frames or len(frames) == 32:
                raise ValueError(f"Bad pickup table for {name}.")
            self.pickups.append((name, colour, scale, frames))

    def pointer(self, pos):
        address = u32(self.program, pos) - self.base
        if not 2048 <= address < len(self.program):
            raise ValueError("Invalid data pointer in PSX executable.")
        return address

    def texture(self, ident, slot):
        return u16(self.program, self.books[ident][0] + slot*2)

    def raw(self, ident):
        record = self.index[ident]
        start = record[3] * 2048
        end = start + record[6]
        if record[1] != 1 or end > len(self.data):
            raise ValueError(f"Archive entry {ident} is missing or truncated.")
        return self.data[start:end]
