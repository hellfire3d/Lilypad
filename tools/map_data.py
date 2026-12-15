"""Convert map geometry, texture animations and pickups to editable FFS data."""
import struct
from pathlib import Path

from archive import MAPS, u16, u32
from sounds import sound_node


TYPES = ("F3", "F4", "FT3", "FT4", "G3", "G4", "GT3", "GT4")
STRIDES = (12, 12, 28, 28, 20, 24, 36, 40)
# MAP_FT4 and MAP_GT4 in mapdisp.H have CLUT and page IDs after UV0 and
# UV1. UV2 and UV3 share the final word. The first color starts at byte 24.
UV_OFFSETS = (12, 16, 20, 22)


def visible_faces(data, groups):
    visible = set()
    for g in range(u16(data, groups+12) * u16(data, groups+14)):
        row = groups + 20 + g*72
        for kind, stride in enumerate(STRIDES):
            start = u32(data, row+12+kind*4)
            for j in range(data[row+kind]):
                visible.add(start+j*stride)
    return visible


def animations(archive, data, ident, header, library, stream):
    targets, scrolls = {}, {}
    if not header:
        return targets, scrolls
    for n in range(u32(data, header+4)):
        row = u32(data, header+8) + n*32
        flags = u16(data, row+20)
        uv = u32(data, row+28)
        faces = [u32(data, uv+i*12) for i in range(u16(data, row+22))]
        if not flags & 3:
            continue
        link = 600000+n
        du, dv, period, u, v, tick = 0,0,1,0,0,0
        if flags & 1:
            du, dv, period, u, v, tick = struct.unpack_from("<bbHBBH", data, row)
        image_tick = 0
        if flags & 2:
            image_tick = u16(data,row+10)*u16(data,row+16)+u16(data,row+18)
        label = f"{MAPS[ident].lower()}_{n}" if flags & 2 else f"Scroll {n+1}"
        stream.write(f"object {link} 8 UVAnimation {label}\n"
                     f"Enabled = true\nDeltaU = {du}\nDeltaV = {dv}\nDuration = {period}\n"
                     f"OffsetU = {u}\nOffsetV = {v}\nTick = {tick}\n"
                     f"ImageTick = {image_tick}\nImageStep = 1\n")
        for face in faces:
            scrolls[face] = link
        if not flags & 2:
            continue
        slots = u32(data, row+12)
        images = [archive.texture(ident, u16(data, slots+i*2))
                  for i in range(u16(data, row+8))]
        path = library.sequence(f"{MAPS[ident].lower()}_{n}", images, u16(data, row+16))
        for face in faces:
            targets[face] = path, images
    return targets, scrolls


def geometry(archive, data, ident, library, stream, face_indices=None):
    grmp = u32(data, 80)
    groups, polys, verts, _, anim = struct.unpack_from("<5I", data, grmp + 8)
    visible = visible_faces(data, groups)
    materials, scrolls = animations(archive, data, ident, anim, library, stream)
    positions = [struct.unpack_from("<3h", data, verts+8+i*8)
                 for i in range(u16(data, verts+4))]
    # It rebuilds membership from the current faces when play starts.
    height=None
    bed=False
    for t in (3,7):
        start=u32(data,polys+24+t*4)
        for i in range(u16(data,polys+4+t*2)):
            pos=start+i*STRIDES[t]
            flags=u16(data,pos+8)
            if t==3 and flags&2 and height is None:
                height=positions[u16(data,pos)][1]
            if flags&4:
                bed=True
    if bed:
        motion=(Path(__file__).resolve().parents[1]/"examples"/"WaterMotion.lua").read_text("utf8").strip()
        stream.write("object 600100 8 Script WaterMotion\nEnabled = true\nAutoHeight = true\n"
                     f"SurfaceHeight = {height if height is not None else 1000}\nTolerance = 50\n"
                     f"StepTicks = 2\nPhase = 0\nStrength = 1\nsource <<LUA\n{motion}\nLUA\n")
    stream.write("[geometry]\n")
    for x, y, z in positions:
        stream.write(f"vertex {x} {y} {z}\n")
    count = 0
    for t, kind in enumerate(TYPES):
        start = u32(data, polys+24+t*4)
        for i in range(u16(data, polys+4+t*2)):
            pos = start + i*STRIDES[t]
            if pos not in visible:
                continue
            if face_indices is not None:
                face_indices[pos] = count
            flags, material, blend = 0, "-", None
            if "T" in kind:
                flags = u16(data, pos+8)
                if pos in materials:
                    material, images = materials[pos]
                else:
                    images = [archive.texture(ident, u16(data, pos+18))]
                    material = library.image(images[0])
                if flags & 1:
                    modes = {library.blend(image) for image in images}
                    if len(modes) != 1:
                        raise ValueError(f"Blend changes within {material}")
                    blend = modes.pop()
            stream.write(f"polygon {kind} {flags} {material}")
            for k in range(int(kind[-1])):
                vertex = u16(data, pos+k*2)
                if vertex >= len(positions):
                    raise ValueError("Invalid vertex in " + MAPS[ident])
                u, v = struct.unpack_from("<BB", data, pos + UV_OFFSETS[k]) if "T" in kind else (0, 0)
                col = pos + (24 if "T" in kind else 8) + (4*k if t >= 4 else 0)
                rgb = data[col:col+3].hex()
                stream.write(f" {vertex} {u} {v} {rgb}")
            if blend:
                stream.write(f" blend {blend}")
            if pos in scrolls:
                stream.write(f" scroll @{scrolls[pos]}")
            stream.write("\n")
            count += 1
    return count


def pickup_records(archive, ident, common, sounds=None):
    pulse = (Path(__file__).resolve().parents[1]/"examples"/"PickupGlow.lua").read_text("utf8").strip()
    name = MAPS[ident]
    data = archive.raw(ident)
    objects = []
    light = None
    entries = u32(data, 88)
    for i in range(u16(data, entries+8)):
        offset = u32(data, entries+12+i*4)
        _, uid, book, flags = struct.unpack_from("<4H", data, offset)
        if name.startswith("CAV") and book == 7:
            light = struct.unpack_from("<3I", data, offset+56)
        if book != 0x8009 and not (name.startswith("CAV") and book == 18):
            continue
        kind = u16(data, offset+56)
        key, colour, scale, frames = archive.pickups[kind]
        image = common.sequence(key, frames, 2) if len(frames) > 1 else common.image(frames[0])
        x, y, z = struct.unpack_from("<3i", data, offset+44)
        hover = f"""StaticGroup = true
Tongueable = true
object {40000+uid} {uid+10000} Script Hover
UseMapGroups = true
Phase = {(uid & 7) << 7}
Speed = 64
source <<LUA
$Fly
LUA
""" if book == 0x8009 else ""
        if book==18 and sounds:
            hover=(f'StaticGroup = true\nTongueable = true\nobject {40000+uid} {uid+10000} Script Hover\n'
                   f'Enabled = true\nUseMapGroups = true\nPhase = {(uid&7)<<7}\nSpeed = 256\n'
                   'Chance = 20\nThreshold = 20\nsource <<LUA\n$FatFirefly\nLUA\n')
            hover+=sound_node(sounds,80000+uid,40000+uid,"Buzz","fly_buzz")+"\n"
        elif hover and sounds:
            voice="glow_worm" if key=="glow_worm" and name.startswith("CAV") else "buzz"
            hover += sound_node(sounds,80000+uid,40000+uid,"Buzz",voice,radii=(256,768))+"\n"
        objects.append((x, y, z, f"""
object {uid+10000} 5 SpriteBillboard {key}_{uid}
SourceId = {uid}
Kind = "{key}"
Position = {x} {y} {z}
Image = "{image}"
Glow = "{common.image(67)}"
GlowScale = 1.75
GlowBlendMode = "{common.blend(67)}"
Tint = {colour & 255} {(colour >> 8) & 255} {(colour >> 16) & 255}
Scale = {scale / 65536}
Visible = {'false' if flags & (1 if book==18 else 3) else 'true'}
{hover}object {790000+uid} {uid+10000} Script PickupGlow
Enabled = true
source <<LUA
{pulse}
LUA
"""))
    return objects, light
