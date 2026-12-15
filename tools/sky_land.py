"""Sky's separate landscape, from RenderSkyLand in mapdisp.c."""
from struct import unpack_from
from archive import u16

# txl_sky_land in frogvram.c. This background has no map-book entry.
IMAGES = (
    1721,1720,1751,1722,1723,1724,1725,1726,1727,1719,1718,1717,1762,1763,1764,1728,
    1729,1730,1731,1732,1733,1734,1735,1736,1737,1738,1739,1740,1741,1742,1743,1744,
    1745,1746,1747,1750,1748,1749,1752,1753,1754,1755,1773,1756,1757,1758,1759,1760,
    1761,1766,1765,1767,1769,1770,1771,1772,1774,1775,1776,1777,1778,1768,1779,1780,
    1781,1782,1783,1784,1785,1786,1787,1788,1789,1790,1791,1792,
)
ROTATIONS = ((0,1,2,3),(2,0,3,1),(3,2,1,0),(1,3,0,2))
UV = ("0 0","255 0","0 255","255 255")
COLORS = {"SKY1":"96 96 96","SKY2":"16 32 48","SKY3":"112 96 64","SKY4":"112 64 48"}


def export_land(archive, target, library):
    data = archive.raw(536)
    width, depth = unpack_from("<HH",data)
    if len(data)!=4+2*width*depth:
        raise ValueError("Invalid SKY_LAND tile grid")
    with (target/"models/sky/land.fmd").open("w",encoding="utf8",newline="\n") as out:
        out.write("fmd 1\npose")
        for z in range(depth+1):
            for x in range(width+1):
                out.write(f" {x*1024-width*512} 6144 {z*1024-depth*512}")
        out.write("\n")
        for z in range(depth):
            for x in range(width):
                tile = u16(data,4+2*(z*width+x))
                image = library.image(IMAGES[tile&0x3fff])
                a = z*(width+1)+x
                out.write(f"polygon FT4 0 {image}")
                for vertex, corner in zip((a+width+1,a+width+2,a,a+1),ROTATIONS[tile>>14]):
                    out.write(f" {vertex} {UV[corner]} 808080")
                out.write("\n")


def landscape(code):
    return f"""object 600120 1 MeshEntity Landscape
Model = "sky/land.fmd"
Tint = {COLORS[code]}
Position = 0 0 0
Yaw = 0
Pitch = 0
Roll = 0
DoubleSided = true
DrawBehind = true
ReceiveShadows = false
Scale = 1
Visible = true
Collision = "None"
object 600121 600120 Script SkyDrift
Enabled = true
source <<LUA
$SkyDrift
LUA"""
