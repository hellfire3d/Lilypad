"""Convert single-part Build 71 MOFs into editable, indexed Lilypad flipbooks."""
from pathlib import Path
import struct

from archive import u16, u32
from map_data import TYPES


def wad(archive, index):
    record = archive.index[index]
    start = record[3] * 2048
    data = archive.data[start:start + record[6]]
    if record[1] != 4 or len(data) != record[6]:
        raise ValueError(f"Invalid WAD {index}")
    result = {}
    pos = 0
    while pos + 16 <= len(data):
        ident, _, size, compression = struct.unpack_from("<4I", data, pos)
        if ident == 0xffffffff:
            break
        pos += 16
        if compression or pos + size > len(data):
            raise ValueError(f"Invalid model record {ident}")
        result[ident] = data[pos:pos + size]
        pos += (size + 3) & ~3
    return result


def sequences(data, name, library):
    animated = {}
    offset = u32(data, 52)
    if not offset:
        return animated
    sequences = {}
    for i in range(u32(data, offset)):
        _, polygon, _, track = struct.unpack_from("<4I", data, offset+4+i*16)
        count = u32(data, track)
        if not 0 < count <= 1024:
            raise ValueError("Invalid texture track")
        frames = tuple(struct.iter_unpack("<HH", data[track+4:track+4+count*4]))
        if frames not in sequences:
            path = library.folder / f"{name}_{len(sequences)}.anim"
            rows = [f"{Path(library.image(image)).name},{duration}\n" for image, duration in frames]
            (library.root / path).write_text("".join(rows), encoding="utf8")
            sequences[frames] = path.as_posix()
        animated[polygon] = sequences[frames]
    return animated


# MR_MPRIM layouts, distinct from the MAP polygon layouts.
STRIDE = (12, 16, 24, 28, 16, 20, 28, 36)
TEXTURE = {2: (18, 8), 3: (10, 12), 6: (22, 12), 7: (28, 16)}


def polygons(data, animated, library, part=16, base=0, normal_base=0):
    pos, remaining = u32(data, part+16), u16(data, part+8)
    while remaining:
        kind, count = struct.unpack_from("<HH", data, pos)
        if kind >= len(STRIDE) or not 0 < count <= remaining:
            raise ValueError("Invalid model polygon block")
        pos += 4
        for _ in range(count):
            material = "-"
            blend = None
            if kind in TEXTURE:
                img, uv = TEXTURE[kind]
                index = u16(data, part+8) - remaining
                image = u16(data, pos+img)
                material = animated.get(index) or library.image(image)
                # PROJECT.C patches each MOF after loading. MRWritePartPrimCodes
                # takes the translucency bit from the original polygon image.
                if library.headers[image][8] & 1:
                    blend = library.blend(image)
            rgb = data[pos+STRIDE[kind]-4:pos+STRIDE[kind]-1].hex()
            row = f"polygon {TYPES[kind]} {int(bool(blend))} {material}"
            # MOF stores quads around the perimeter. The renderer uses strips.
            order = (0, 1, 3, 2) if kind % 2 else (0, 1, 2)
            normals = []
            for corner in order:
                index = corner if kind >= 4 else 0
                normals.append(normal_base+u16(data, pos+2*(len(order)+index)))
                u, v = (0, 0)
                if kind in TEXTURE:
                    u, v = struct.unpack_from("<BB", data, pos+uv+(0, 4, 8, 10)[corner])
                row += f" {base+u16(data, pos+2*corner)} {u} {v} {rgb}"
            if blend:
                row += f" blend {blend}"
            yield row
            yield "shade " + " ".join(map(str, normals))
            remaining -= 1
            pos += STRIDE[kind]


def convert(data, location, library, names=(), shared=None):
    if data[1:4] != b"FOM" or u32(data, 12) != 1 or u32(data, 8) & 8:
        raise ValueError(f"Expected a single-part MOF for {location}")
    poses, vertices = struct.unpack_from("<HH", data, 18)
    result = ["fmd 1"]
    # Checkpoint colour variants share the first model's vertex cels.
    source = shared or data
    if (poses, vertices) != struct.unpack_from("<HH", source, 18):
        raise ValueError("Mismatched model variants")
    for pose in range(poses):
        start = u32(source, u32(source, 28) + pose*16)
        coords = [str(axis) for v in range(vertices)
                  for axis in struct.unpack_from("<3h", source, start+v*8)]
        result.append("pose " + " ".join(coords))
        normals = u32(source, u32(source, 28) + pose*16+4)
        result.append("normals " + " ".join(str(axis) for v in range(u16(source, 22))
                       for axis in struct.unpack_from("<3h", source, normals+v*8)))
    actions = u32(data, 56)
    if actions:
        for i in range(u16(data, actions+2)):
            length, first = struct.unpack_from("<HH", data, actions+4+4*i)
            action = names[i] if i < len(names) else f"Action{i}"
            # GEN_GOLD's unused Sit starts after the last cel. Several unused
            # SKY_SQUADRON actions end at 257 in a 29-pose model. Omit these
            # invalid ranges without renumbering subsequent valid actions.
            if not length or first+length>poses:
                continue
            result.append(f"clip {action} {first} {length}")
    result.extend(polygons(data, sequences(data, location.stem, library), library))
    location.parent.mkdir(parents=True, exist_ok=True)
    location.write_text("\n".join(result)+"\n", encoding="utf8")


def lily_models(archive, target, common, sub):
    from rigid import convert_rigid, FROG_ACTIONS, FROG_PARTS
    general, multi, level = (wad(archive, i) for i in (99, 111, 456))
    root = target / "models"
    convert(general[109], root/"gen/gold.fmd", common, ("Hop","Croak","LookAround","Excited","Backflip","Sit"))
    convert(multi[120], root/"gen/multiplayer.fmd", common, ("Hop", "Sit", "SuperJump", "Scared"))
    convert_rigid(general[110], root/"gen/frog.fmd", common, FROG_ACTIONS, FROG_PARTS)
    convert_rigid(level[421], root/"sub/dog.fmd", sub)
    convert_rigid(level[447], root/"sub/bird.fmd", sub)
    for i in range(5):
        convert(general[101+i], root/f"gen/checkpoint{i+1}.fmd", common, shared=general[101])
    for index, name in ((402, "log"), (403, "turtle"), (409, "kennel"), (411, "lily"),
                        (412, "pad"), (426, "bullrush"), (430, "fish"), (431, "butterfly"),
                        (453, "orange"), (454, "purple"), (455, "blue")):
        convert(level[index], root/f"sub/{name}.fmd", sub, ("Swim", "Dive") if index == 403 else ())
