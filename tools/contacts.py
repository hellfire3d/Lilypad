"""Read MOF vertex hilites, collision primitives and map form bounds."""
import struct

from script_values import children
from archive import u16, u32
from transforms import basis, vector
from rigid import FROG_PARTS


def contact_points(data):
    model = data[u32(data, u32(data, 24)):]
    serial = 400000
    for i in range(u32(model, 12)):
        part = 16+i*44
        start = u32(model, part+20)
        for j in range(u16(model, part+10)):
            kind, flags, index = struct.unpack_from("<BBH", model, start+12*j)
            if kind != 0:
                continue
            if not flags & 1 or index >= u16(model, part+4):
                raise ValueError("Invalid frog collision vertex")
            name = FROG_PARTS[i]
            yield f"object {serial} 12 CollisionPoint {name}"
            yield f'Part = "{name}"\nVertex = {index}\nEnabled = true'
            serial += 1


def read_primitive(model, ptr, uid, part=16):
    if not ptr or ptr+36 > len(model):
        raise ValueError(f"Missing collision primitive on entity {uid}")
    kind, flags = struct.unpack_from("<2H", model, ptr)
    # COLLIDE.C ReactFrogWithCollPrim treats the old value 0 as deadly too.
    reaction = u16(model, ptr+30)
    if kind > 4 or reaction > 3:
        raise ValueError(f"Unexpected collision primitive on entity {uid}")
    offset = struct.unpack_from("<3h", model, ptr+12)
    size = struct.unpack_from("<3H", model, ptr+24)
    if kind == 0:
        shape = "CollisionBox"
        fields = f"HalfSize = {vector(size)}"
        extent = sum(x*x for x in size)
    else:
        shape = "CollisionSphere"
        extent = u32(model, ptr+20)
        fields = f"RadiusSquared = {extent}"
        if kind != 4:
            shape = "CollisionCylinder"
            axis, half_length = "XYZ"[kind-1], size[kind-1]
            fields += f'\nAxis = "{axis}"\nHalfLength = {half_length}'
            extent += half_length**2
    # MR_STAT.C resolves cp_matrix as an index into this part's MR_MAT
    # array. Keep the signed columns intact. Translation comes from Offset.
    index = u32(model, ptr+32)
    if index != 0xffffffff:
        matrices = u32(model, part+32)
        start = matrices+index*32
        if not matrices or start+32 > len(model):
            raise ValueError(f"Invalid collision matrix on entity {uid}")
        fields += "\n"+"\n".join(basis(model,start))
    fields = f"Offset = {vector(offset)}\n{fields}\nEnabled = {str(not flags & 256).lower()}"
    fields += '\nReaction = "' + ("Deadly","Deadly","Bounce","Form")[reaction] + '"'
    return shape, fields, sum(x*x for x in offset) + extent, bool(flags & 2)


def primitive_collision(model, uid, death="Squished"):
    # MR_COLL.C scans the rigid parts in file order and stops on the first hit.
    rigid = bool(u32(model,8) & 8)
    static = model[u32(model,u32(model,24)):] if rigid else model
    nodes = []
    _, radius = form_bounds(model,False)
    for i in range(u32(static,12) if rigid else 1):
        part = 16+44*i
        ptr = u32(static,part+28)
        while ptr:
            shape, fields, bound, last = read_primitive(static,ptr,uid,part)
            if rigid:
                fields += f'\nPart = "Part{i}"'
            else:
                radius = max(radius,bound+100)
            n = len(nodes)
            serial = 410000+uid if not n else 1000000+(n-1)*65536+uid
            name = "Body" if not n else f"Body {n+1}"
            nodes.append(f"object {serial} {20000+uid} {shape} {name}\n{fields}")
            if last:
                break
            ptr += 36
    if not nodes:
        raise ValueError(f"Missing collision volume for entity {uid}")
    yield f'Collision = "Trigger"\nRadiusSquared = {radius}'
    yield f'DeathAnimation = "{death}"\nFlatten = true'
    yield from nodes


def exhaust(model, uid, override=None):
    """ENTITY.C CreateLiveEntitySpecials uses the base cel's vertex."""
    if u32(model,8)&8 or u32(model,12)!=1:
        raise ValueError("Expected a single-part vehicle model")
    for j in range(u16(model,26)):
        kind,flags,index=struct.unpack_from("<BBH",model,u32(model,36)+12*j)
        if kind!=3:
            continue
        if not flags&1 or index>=u16(model,20):
            raise ValueError(f"Invalid exhaust attachment for entity {uid}")
        point=override or struct.unpack_from("<3h",model,u32(model,u32(model,28))+8*index)
        parent=3100000+j*65536+uid
        yield f'object {parent} {20000+uid} Script Exhaust'
        yield 'Enabled = true\nsource <<LUA\n$Exhaust\nLUA'
        fields=dict(Offset=point, Chance=2, Capacity=25, Lifetime=8,
                    Motion=dict(Velocity=(0,0,-16), Spread=8, Gravity=-1),
                    Appearance=dict(Image="$TIP", BlendMode="$EXHAUST_BLEND", Scale=0.5,
                                    DepthOffset=16, FadeStep=16))
        yield from children(parent,fields,8000000+(j*65536+uid)*32)


def car_collision(model, uid, chance=4, offset_z=256, exhaust_offset=None, engine=False):
    yield "UseMapGroups = true"
    yield from primitive_collision(model,uid)
    yield from exhaust(model,uid,exhaust_offset)
    parent=30000+uid
    yield f"object {parent} {20000+uid} Script Traffic"
    yield 'Enabled = true\nsource <<LUA\n$Traffic\nLUA'
    fields=dict(WaitTicks=10, HornChance=chance, HornThreshold=20, HornOffset=(0,0,offset_z))
    if engine:
        fields["PitchBend"]=dict(Minimum=48, Maximum=84, SpeedShift=3, RangeShift=7, Center=64)
    yield from children(parent,fields,5000000+uid*32)


def form_bounds(model, thick):
    # mapload.C replaces fo_max_y unless FORM_BOOK_THICK_FORM is set.
    if u32(model, 8) & 8:
        anim_model = u32(model, u32(model, 16)+8)
        boxes = [u32(model, anim_model+12)]
    else:
        boxes = [u32(model, u32(model, 28)+16*i+8) for i in range(u16(model, 18))]
    if not boxes or not boxes[0]:
        raise ValueError("Missing collision bounds for form")
    bottom = 0x7fff if thick else struct.unpack_from("<h", model, boxes[0]+7*8+2)[0]
    # MAPLOAD_MOF_RADIUS_EXTEND is added to the squared radius.
    radius2 = max(sum(c*c for c in struct.unpack_from("<3h", model, bbox+8*i))
                  for bbox in set(boxes) if bbox for i in range(8)) + 100
    return bottom, radius2


def collision_bounds(data, form, model, thick, *, include_radius=True):
    f = u32(data, u32(data,84)+8+form*4)
    width, depth, x, z = struct.unpack_from("<4h", data, f+4)
    y = struct.unpack_from("<h", data, u32(data, f+12)+2)[0]
    bottom, radius2 = form_bounds(model, thick)
    yield f"BoundsOrigin = {x} {y} {z}\nBoundsSize = {width*256} {bottom-y} {depth*256}"
    if include_radius:
        yield f"RadiusSquared = {radius2}"
    return f,width,depth


def form_squares(data, form, width, depth, parent, serial):
    """FORM_DATA is row-major. Keep the height relative to BoundsOrigin."""
    if u16(data, form) != 1:
        raise ValueError(f"Expected one platform form state on {parent}")
    record = u32(data, form+12)
    kind, base, flags, heights = struct.unpack_from("<HhII", data, record)
    if kind not in (0, 1):
        raise ValueError(f"Unsupported platform height mode {kind}")
    for i in range(width*depth):
        z, x = divmod(i, width)
        offset = struct.unpack_from("<h", data, heights+2*i)[0]-base if kind else 0
        yield (f"object {serial+i} {parent} FormSquare Tile {x}, {z}\n"
               f"X = {x}\nZ = {z}\nHeightOffset = {offset}\nFlags = {u16(data,flags+2*i)}")
