"""Editable script children for the two PATH_INFO diving platforms."""


from script_values import children


def diver(uid, name, timing, count=1):
    # SUB turtles end at PATH_INFO. Only ORG turtles and JUN hippos
    # have the three following words read by PREPARE_REGISTERS.
    surface, submerged, stays = timing if timing is not None else (0, 0, 1)
    fields = dict(Dives=not stays, SurfaceTicks=surface, SubmergedTicks=submerged)
    if name == "Turtle":
        fields.update(Depth=128, Step=8, DrownDepth=128,
                      Actions=dict(SwimAction="Swim", DiveAction="Dive",
                                   RestartSwim=timing is None, UseDiveColors=timing is None or not stays),
                      Surfacing=dict(SurfaceOffset=(0,0,256), SurfaceThreshold=20))
    else:
        fields.update(Depth=192, DiveStep=8, RiseStep=12, DrownDepth=128,
                      Calls=dict(CallChance=4, CallThreshold=32, IdleTicks=20))
    offset = -64 if name == "Turtle" and timing is not None else 0
    fields["Ripple"] = dict(Image="$RIPPLE", HalfWidth=128, DepthOffset=-16,
                            RippleOffset=(0,offset,0), Count=count, ShellSpacing=256)
    parent = 30000 + uid
    yield "UseMapGroups = true"
    yield f"object {parent} {20000+uid} Script {name}\nEnabled = true\nsource <<LUA\n${name}\nLUA"
    yield from children(parent, fields, 2000000 + uid*32)
