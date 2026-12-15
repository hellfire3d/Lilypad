"""Build 71 XAR part transforms and action indices, from MR_ANIM and MR_QUAT."""
import struct
from archive import u16, u32
from models import polygons

FROG_PARTS = """Tail LeftThigh LeftCalf LeftFoot RightThigh RightCalf RightFoot Head
LeftBicep LeftHand LeftForearm RightBicep RightForearm RightHand Jaw Throat""".split()
FROG_ACTIONS = """AutoHop Backflip Squished Wait1 Timeout Struggle Falling Trigger Drown
Complete Bitten Freefall Flop Ouch Pant Roll Hop SuperJump Pant2 Wait3 SuperHop Wait2
Slip Pop SlipRight SlipLeft Crash Phew LookDown LookUp LookLeft LookRight Dance Mown""".split()


def transform(data, offset, index):
    if data[:2] == b"11":
        *matrix, a, b, c = struct.unpack_from("<9bx3h", data, offset+16*index)
        return [n << 5 for n in matrix] + [a, b, c]
    if data[:2] != b"12":
        raise ValueError("Unsupported XAR transform type")
    w, x, y, z, a, b, c = struct.unpack_from("<4b3h", data, offset+10*index)
    return [4096-2*(y*y+z*z), 2*(x*y+w*z), 2*(x*z-w*y),
            2*(x*y-w*z), 4096-2*(x*x+z*z), 2*(y*z+w*x),
            2*(x*z+w*y), 2*(y*z-w*x), 4096-2*(x*x+y*y), a, b, c]


def convert_rigid(data, location, library, actions=(), names=()):
    model_set = u32(data, 16)
    cels = u32(data, model_set+12)
    transforms = u32(data, u32(data, 20)+12)
    static = data[u32(data, u32(data, 24)):]
    parts = u32(static, 12)
    if u16(data, 12) != 1 or u16(data, 14) != 1 or not 0 < parts <= 128:
        raise ValueError("Expected one XAR model")
    header, faces = ["fmd 1"], []
    base = normal_base = 0
    for i in range(parts):
        part = 16+i*44
        name = names[i] if names else f"Part{i}"
        offset = u32(static, u32(static, part+12))
        count = u16(static, part+4)
        vertices = [str(n) for j in range(count)
                    for n in struct.unpack_from("<3h", static, offset+8*j)]
        header.append(f"part {name} " + " ".join(vertices))
        normals = u32(static, u32(static, part+12)+4)
        n = u16(static, part+6)
        header.append("normals " + " ".join(str(v) for j in range(n)
                      for v in struct.unpack_from("<3h", static, normals+8*j)))
        faces.extend(polygons(static, {}, library, part, base, normal_base))
        base += count
        normal_base += n
    frames = []
    for i in range(u16(data, cels)):
        count, n, duration, flags, timeline, indices = struct.unpack_from(
            "<4H2I", data, u32(data, cels+4)+i*16)
        if n != parts or flags != 1:
            raise ValueError("Unsupported XAR cel layout")
        action = actions[i] if actions else f"Action{i}"
        header.append(f"clip {action} {len(frames)} {duration}")
        for tick in range(duration):
            cel = u16(data, timeline+2*tick)
            if cel >= count:
                raise ValueError("XAR pose outside action")
            values = [str(v) for j in range(parts) for v in transform(
                data, transforms, u16(data, indices+2*(cel*parts+j)))]
            frames.append("transforms " + " ".join(values))
    location.parent.mkdir(parents=True, exist_ok=True)
    location.write_text("\n".join(header+frames+faces)+"\n", encoding="utf8")
