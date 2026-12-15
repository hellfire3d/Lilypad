"""Fetch just the Studio widgets required by the Windows editor."""
from pathlib import Path
from concurrent.futures import ThreadPoolExecutor
import urllib.request
import sys
from studio_grid import generate

REV = "66c75cf22671137bfcc4e2c9e9962bfc7fd3065f"
BASE = f"https://raw.githubusercontent.com/OpenRBX-org/OpenRBX/{REV}/"
OUT = Path(sys.argv[1])
WIDGETS = ("WhidbeyStyle", "PaneCaption", "WorkspaceTabButtons", "NativeWindow",
           "TreeWidget", "ImageManager", "Resources", "SystemColorDialog",
           "Dialog", "ReportControl", "SplitterPane")
ICONS = ("new_document", "open_document", "save", "undo", "redo",
         "cut_clipboard", "copy_clipboard", "paste_clipboard")
files = [widget + ext for widget in WIDGETS for ext in (".cpp", ".h")]
files += ["CommandBarsOptions.h", "CommandIds.h", "LICENSE", "res/png_133.png",
          "Quadric.cpp", "Quadric.h",
          "res/bitmap_137.bmp", "res/bitmap_135.bmp", "res/bitmap_145.bmp", "res/bitmap_196.bmp", "res/table_16.png",
          "PropGrid.h", "PropGrid.cpp", "SelectionCaption.cpp", "SettingsDialog.cpp"]
files += [f"res/{name}_16{suffix}.png" for name in ICONS for suffix in ("", "_d", "_h")]


def fetch(name):
    target = OUT / name
    if target.is_file():
        return
    target.parent.mkdir(parents=True, exist_ok=True)
    path = name if name == "LICENSE" else "Client/Studio/" + name
    if name == "CommandIds.h":
        path = "Client/Common/CommandIds.h"
    if name.startswith("Quadric."):
        path = "Client/Rendering/AppDraw/" + ("include/appdraw/" if name.endswith(".h") else "") + name
    with urllib.request.urlopen(BASE + path, timeout=40) as response:
        data = response.read()
    target.write_bytes(data)


with ThreadPoolExecutor(8) as pool:
    list(pool.map(fetch, files))
generate(OUT)

# The mesh generator only needs an output stream for its Ogre primitives.
for name, first, end, replacement in (
    ("Quadric.h", "#include <OgreColourValue.h>", "namespace Ogre", '#include "mesh_sink.h"\n'),
    ("Quadric.cpp", '#include "appdraw/Quadric.h"', "#include <cmath>", '#include "StudioQuadric.h"\n'),
):
    source = (OUT / name).read_text("utf8")
    adapted = source[:source.index(first)] + replacement + source[source.index(end):]
    adapted = adapted.replace("namespace Ogre", "namespace handles")
    target = OUT / ("Studio" + name)
    if not target.exists() or target.read_text("utf8") != adapted:
        target.write_bytes(adapted.encode("utf8"))
