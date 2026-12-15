"""ZONE.C uses inclusive grid bounds. Camera coordinates are player-relative."""
from math import atan2, degrees, hypot
import struct
from archive import u16, u32
from transforms import vector


def camera_fields(source, target):
    x, y, z = (b-a for a,b in zip(source, target))
    return (f"Position = {vector(source)}\nDistance = {hypot(x,y,z)}\n"
            f"Pitch = {degrees(atan2(y,hypot(x,z)))}\nYaw = {degrees(atan2(x,z))}")


def camera_zones(data):
    header = u32(data,92)
    graph = u32(data,80)
    grid = u32(data,graph+20)
    vertices = u32(data,graph+16)+8
    width, depth, dx, dz = struct.unpack_from("<4H",data,grid+4)
    squares = grid+12+width*depth*4
    sx,sz = struct.unpack_from("<2H",data,u32(data,76)+4)
    bx,bz = -(width*dx)//2, -(depth*dz)//2

    def bounds(box):
        x,z,x1,z1 = box
        return (f"Minimum = {bx+x*dx} 0 {bz+z*dz}\n"
                f"Maximum = {bx+(x1+1)*dx-1} 0 {bz+(z1+1)*dz-1}")

    def origin(box):
        x,z,x1,z1 = box
        if x<=sx<=x1 and z<=sz<=z1:
            x,z = sx,sz
        else:
            x,z = (x+x1)//2,(z+z1)//2
        y = 0
        if 0<=x<width and 0<=z<depth:
            n,_,first = struct.unpack_from("<BBH",data,grid+12+4*(z*width+x))
            if n:
                poly = u32(data,squares+8*(first+n-1)+4)
                ids = struct.unpack_from("<4H",data,poly)
                y = sum(struct.unpack_from("<h",data,vertices+8*i+2)[0] for i in ids)>>2
        return f"{bx+x*dx+dx//2} {y} {bz+z*dz+dz//2}"

    serial = 100000
    for i in range(u32(data,header+4)):
        p = u32(data,header+8+4*i)
        kind,count = struct.unpack_from("<HH",data,p)
        if kind != 0:
            raise ValueError("Unexpected zone type")
        regions = [struct.unpack_from("<4h",data,u32(data,p+12)+j*8) for j in range(count)]
        box = struct.unpack_from("<4H",data,p+4)
        flags,direction = struct.unpack_from("<Hh",data,p+16)
        parent = serial
        serial += 1
        yield f"object {parent} 1 CameraZone CameraZone {i+1}\nEnabled = true\n{bounds(box)}"
        yield f"PreviewOrigin = {origin(regions[0] if regions else box)}\nDirection = {direction}"
        yield f"Flags = {flags}"
        shots = [struct.unpack_from("<3h2x3h",data,p+20+j*16) for j in range(4)]
        for j,shot in enumerate(shots):
            if j and len(set(shots))==1:
                break
            name = ("Camera","East","South","West")[j]
            yield f"object {serial} {parent} Camera {name}\nHeading = {j}"
            yield camera_fields(shot[:3],shot[3:])
            serial += 1
        for j,region in enumerate(regions):
            yield f"object {serial} {parent} CameraRegion Region {j+1}\n{bounds(region)}"
            serial += 1
