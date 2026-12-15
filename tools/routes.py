"""Original PATH segment order, distances and smoothing data from MAPs."""
from struct import unpack_from

from archive import u32

PATH_BASE = 200000


def path_ref(index):
    return f"@{PATH_BASE + index}"


def runner(data,e,flags):
    yield f"ProjectOnLand = {str(bool(flags&32)).lower()}\nLocalAlign = {str(bool(flags&64)).lower()}"
    yield f"AlignToPath = {'false' if flags & 16 else 'true'}\nYaw = 0"
    path, segment, distance, mode, speed = unpack_from("<5H", data, e+24)
    yield f"Path = {path_ref(path)}\nPathOffset = 0 0 0\nSegment = {segment}\nDistance = {distance}\nSpeed = {speed}"
    yield f"Repeat = {'true' if mode & 8 else 'false'}"
    yield f"Backwards = {str(bool(mode & 2)).lower()}\nOneShot = {str(bool(mode & 4)).lower()}"
    yield f"RunnerActive = {'false' if flags & 4 else 'true'}"


def routes(data):
    header = u32(data, 96)
    count = u32(data, header+4)
    if not count:
        return
    yield "object 199999 1 Folder Paths"
    serial = PATH_BASE + count
    for i in range(count):
        path = u32(data, header+8+i*4)
        yield f"object {PATH_BASE+i} 199999 Path Path {i+1}"
        for j in range(u32(data, path+4)):
            p = u32(data, path+8+j*4)
            kind, length = unpack_from("<II", data, p)
            name = ("Spline", "Arc", "Line")[kind]
            yield f"object {serial} {PATH_BASE+i} {name}Segment {j+1} - {name}"
            serial += 1
            yield f"Length = {length}"
            if kind == 0:
                # MR_SPLINE_MATRIX rows and GetSplineParamFromLength's
                # four intervals. Preserve all signed integer coefficients.
                for k, key in enumerate(("Cubic", "Quadratic", "Linear", "Constant")):
                    yield field(key, unpack_from("<3i", data, p+8+k*12))
                for k in range(4):
                    yield f"Threshold{k+1} = {unpack_from('<i', data, p+56+4*k)[0]}"
                    yield field(f"Smoothing{k+1}", unpack_from("<3i", data, p+72+12*k))
            else:
                yield field("Start", unpack_from("<3h", data, p+8))
                yield field("Center" if kind == 1 else "End", unpack_from("<3h", data, p+16))
                if kind == 1:
                    yield field("Normal", unpack_from("<3h", data, p+24))
                    radius, pitch = unpack_from("<2i", data, p+32)
                    yield f"Radius = {radius}\nPitch = {pitch}"


def field(key, values):
    return key + " = " + " ".join(map(str, values))
