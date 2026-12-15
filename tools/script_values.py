"""Write typed Explorer children in a reserved block per controller."""
import re
from decimal import Decimal
from typing import NamedTuple


class Reference(NamedTuple):
    target: int


class WorldOffset(NamedTuple):
    origin: str
    value: tuple


def children(parent, fields, first, *, capacity=32):
    ids = iter(range(first, first+capacity))

    def write(owner, settings):
        siblings = {}
        for key, value in settings.items():
            slot = next(ids)
            siblings[key] = slot
            if isinstance(value, dict):
                yield f"object {slot} {owner} Folder {key}"
                yield from write(slot, value)
                continue
            origin = None
            if isinstance(value, WorldOffset):
                origin = siblings[value.origin]
                value = value.value
            kind = {bool:"Bool", int:"Int", float:"Number", str:"String",
                    tuple:"Vector3", Reference:"Object"}[type(value)]
            if kind == "Object":
                value = f"@{value.target}"
            elif kind == "Vector3":
                value = " ".join(map(str, value))
            elif kind == "Bool":
                value = str(value).lower()
            elif kind == "String":
                if _file_name(key, value):
                    kind = "FileName"
                value = f'"{value}"'
            yield f"object {slot} {owner} {kind}Value {key}\nValue = {value}"
            if origin is not None:
                yield f"PointOrigin = @{origin}"

    yield from write(parent, fields)


def controller(uid, name, fields, *, template=None, owner=20000):
    parent = 30000 + uid
    yield f"object {parent} {owner+uid} Script {name}"
    yield f"Enabled = true\nsource <<LUA\n${template or name}\nLUA"
    yield from children(parent, fields, 5000000+uid*32)


def _file_name(key, value):
    return key in ("NextLevel", "RevisitLevel", "CreditsLevel", "OutroLevel", "Image", "Tip") or \
        value.lower().endswith((".png", ".anim", ".wav", ".fmd", ".ffs"))


def _setting_type(key, value):
    if value.startswith('"'):
        return "FileNameValue" if _file_name(key, value[1:-1]) else "StringValue"
    if value.startswith("@"):
        return "ObjectValue"
    if value in ("true", "false"):
        return "BoolValue"
    if len(value.split()) == 3:
        return "Vector3Value"
    if re.fullmatch(r"-?\d+", value) and not key.endswith(("Scale", "Gain", "Strength")):
        return "IntValue"
    float(value)
    return "NumberValue"


def expand_script_settings(template):
    """Compile importer settings into children after all placeholders resolve."""
    ids = iter(range(1 + max(map(int, re.findall(r"^object (\d+) ", template, re.M)), default=0), 2**31))

    def expand(match):
        header, parent, settings, source = match.groups()
        enabled = "true"
        nodes = []
        for line in settings.splitlines():
            if not line.strip():
                continue
            key, value = line.split(" = ", 1)
            if key == "Enabled":
                enabled = value
                continue
            kind = _setting_type(key, value)
            nodes.append(f"object {next(ids)} {parent} {kind} {key}\nValue = {value}")
        return "\n".join([header, f"Enabled = {enabled}", source, *nodes])

    scene = re.sub(r"^(object (\d+) \d+ Script [^\n]+)\n((?:\w+ = [^\n]*\n|\n)*)"
                   r"(source <<LUA\n.*?^LUA$)", expand, template, flags=re.M | re.S)
    # Only expand numeric data. Quoted paths and embedded Lua stay verbatim.
    return re.sub(r"^source <<LUA\n.*?^LUA$|^\w+ = [-+.\d eE]+$",
                  lambda m: m[0] if m[0].startswith("source ") else re.sub(
                      r"[-+.\d]+[eE][+-]?\d+", lambda n: format(Decimal(n[0]), "f"), m[0]),
                  scene, flags=re.M | re.S)
