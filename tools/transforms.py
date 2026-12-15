"""Preserve the signed columns of PSX matrices as editable FFS vectors."""
from struct import unpack_from


def vector(v):
    return " ".join(map(str, v))


def basis(data, offset, *, omit_identity=False):
    matrix = unpack_from("<9h", data, offset)
    if omit_identity and matrix == (4096,0,0,0,4096,0,0,0,4096):
        return
    for i,axis in enumerate("XYZ"):
        yield f"Basis{axis} = {vector(matrix[i::3])}"


def placement(data, entity, *, omit_identity=False):
    # ENTSTR_STATIC starts with MR_MAT. User rotations are relative to it.
    position = unpack_from("<3i", data, entity+44)
    yield f"Position = {vector(position)}\nYaw = 0"
    yield from basis(data, entity+24, omit_identity=omit_identity)
