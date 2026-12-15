"""Read PP20 assets in the PlayStation options WAD (MR_M_PAK.S)."""


def unpack(data, expected):
    if len(data)<12 or data[:4]!=b"PP20" or data[-1]>31:
        raise ValueError("Invalid PP20 header")
    size = int.from_bytes(data[-4:-1],"big")
    widths = data[4:8]
    if not size or size!=expected or not all(0<w<=24 for w in widths):
        raise ValueError("Invalid PP20 size or offset widths")
    out = bytearray(size)
    pos = len(data)-4
    bits = left = 0

    # Read from the end, least significant bit first, but assemble
    # the result of each read from its most significant bit.
    def read(count):
        nonlocal pos,bits,left
        value = 0
        for _ in range(count):
            if not left:
                if pos<=8:
                    raise ValueError("Truncated PP20 bit stream")
                pos -= 1
                bits,left = data[pos],8
            value = (value<<1) | (bits&1)
            bits >>= 1
            left -= 1
        return value

    def extended(count, width):
        while True:
            extra = read(width)
            count += extra
            if extra!=(1<<width)-1:
                return count

    read(data[-1])
    end = size
    while end:
        if not read(1):
            count = extended(1,2)
            if count>end:
                raise ValueError("Invalid PP20 literal length")
            for _ in range(count):
                end -= 1
                out[end] = read(8)
            if not end:
                break
        code = read(2)
        offset = read(7 if code==3 and not read(1) else widths[code])
        count = extended(5,3) if code==3 else code+2
        if count>end or end+offset>=size:
            raise ValueError("Invalid PP20 back reference")
        for _ in range(count):
            out[end-1] = out[end+offset]
            end -= 1
    return bytes(out)
