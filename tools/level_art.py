"""Level select texture pairs in SELECT.C order, US Build 71."""
from archive import THEMES
from models import wad
from powerpacker import unpack
from textures import Library

# Map, preview, title, search text transcribed from the title bitmap.
LEVELS = (
    ("ORG1",199,1652,"Retro Level 1"),
    ("ORG2",257,1648,"Retro Level 2"),
    ("ORG3",258,1649,"Retro Level 3"),
    ("ORG4",259,1650,"Retro Level 4"),
    ("ORG5",260,1651,"Retro Level 5"),
    ("SUB1",200,1646,"Lily Islands"),
    ("SUB2",267,1642,"Bow Wow Falls"),
    ("SUB3",268,1643,"Mower Mania"),
    ("SUB4",269,1644,"Spinning Lilies"),
    ("SUB5",270,1645,"Bow Wow Revenge"),
    ("FOR1",254,1635,"Honey Bee Hollow"),
    ("FOR2",255,1634,"Canopy Capers"),
    ("VOL1",276,1620,"Scorching Switches"),
    ("VOL3",278,1622,"Platform Madness"),
    ("VOL2",277,1621,"Lava Rush"),
    ("CAV1",250,1640,"Dark Dark Cavern"),
    ("CAV3",1218,1639,"Frogger Goes Skiing"),
    ("CAV4",940,1638,"Webs Cavern"),
    ("SKY1",263,1632,"Looney Balloons"),
    ("SKY3",265,1631,"Time Flies"),
    ("SKY4",266,1629,"Loonier Balloons"),
    ("SKY2",264,1630,"Airshow Antics"),
    ("SWP1",271,1656,"Bang Bang Barrel"),
    ("SWP4",274,1653,"Slime Sliding"),
    ("SWP3",273,1655,"Uncanny Crusher"),
    ("SWP2",272,1654,"Boom Boom Barrel"),
    ("SWP5",275,1667,"Reservoir Frogs"),
    ("DES1",197,1628,"Cactus Point"),
    ("DES2",198,1627,"Crumbled Point"),
    ("DES3",251,1626,"Tumbling Valley"),
    ("DES4",252,1624,"Big Boulder Alley"),
    ("DES5",253,1625,"Boulder Alley"),
    ("JUN1",256,1636,"Tropical Trouble"),
)


def export_level_art(archive, target, levels):
    options = wad(archive,46)
    maps = {entry["scene"][:-4]:entry for entry in levels}
    libraries = {}
    titles = {}
    for code,preview,title,name in LEVELS:
        theme = code[:3]
        if theme not in libraries:
            index = 89+THEMES.index(theme)
            payload = unpack(options[index],archive.index[index][7]&0xffffff)
            libraries[theme] = Library(archive,target,index,"select/"+theme.lower(),payload)
        library = libraries[theme]
        maps[code].update(name=name,preview=library.image(preview),title=library.image(title))
        titles[code] = (library.image(title), *library.headers[title][-2:])
    # LoadSave.c swaps the library id on the original Jungle menu entry.
    for key in ("title","preview"):
        maps["JUN2"][key]=maps["JUN1"][key]
    maps["JUN2"]["name"]=maps["JUN1"]["name"]+" (Revisit)"
    order = {row[0]+".ffs":i for i,row in enumerate(LEVELS)}
    levels.sort(key=lambda entry: order.get(entry["scene"],len(order)))
    return sum(len(lib.exported) for lib in libraries.values()), titles
