"""Build a playable scene for each single-player MAP."""
import io
import math
import re
import struct
from archive import MAPS, u16, u32
from models import lily_models, wad
from map_data import geometry, pickup_records
from camera_zones import camera_fields, camera_zones
from transforms import vector
from hud import TIMER_DIGITS, bonus_panel, help_labels, hud, results_panel, score_images, start_panel
from routes import routes
from entities import entities, pop_ring
from retro import retro_models, gold_hud
from contacts import contact_points
from rigid import FROG_ACTIONS, FROG_PARTS
from script_values import children, expand_script_settings
from sounds import ambience, export_sounds, sound_node
from suburbia import extra_models
from themes import THEME_NAMES, convert_models, LEVEL_WADS, MUSIC
from sky_land import export_land, landscape
from jungle import jungle_models, temple
from swamp import swamp_models, swamp_ambience
from caves import cave_models
from demos import demo, recording

def animator_settings(code):
    # froganim.c FROGSCR_PLAY_SCRIPT_IF_command consumes the ordinary
    # random draw even on the fifth glance in Jungle and Volcano.
    settings = {
        "Timing": dict(IdleDelay=30, FallingDelay=8, FreefallDelay=5,
                       PhewInterval=5 if code.startswith(("JUN", "VOL")) else 0),
        "Actions": {name+"Action": name for name in FROG_ACTIONS},
    }
    return "\n".join(children(28, settings, 400, capacity=64))


def world(data, surfaces, demo_tile=None):
    gr = u32(data, 80)
    grid = u32(data, gr+20)
    verts = u32(data, gr+16)+8
    width, depth, dx, dz = struct.unpack_from("<4H", data, grid+4)
    if (dx, dz) != (256, 256):
        raise ValueError("Unexpected map grid")
    squares = grid+12+4*width*depth
    general = u32(data, 76)
    sx, sz, facing = struct.unpack_from("<3H", data, general+4)
    start = demo_start = None
    lines = ["object 300000 8 Folder Collision Grid"]
    serial = 310000
    previous = None
    for i in range(width*depth):
        n, average, base = struct.unpack_from("<BBH", data, grid+12+4*i)
        z, x = divmod(i, width)
        if not n:
            continue
        col, row = x-width//2, z-depth//2
        if previous != z:
            lines.append(f"object {300001+z} 300000 Folder Row {row}")
            previous = z
        stack = 301000+i
        lines.append(f"object {stack} {300001+z} GridStack Tile {col}, {row}")
        lines.append(f"TileX = {col}\nTileZ = {row}\nAverage = {-average*64}")
        for layer in range(n):
            flags, poly = struct.unpack_from("<II", data, squares+8*(base+layer))
            indices = struct.unpack_from("<4H", data, poly)
            heights = [struct.unpack_from("<h", data, verts+8*v+2)[0] for v in indices]
            height = sum(heights) >> 2
            lines.append(f"object {serial} {stack} GridSquare Layer {layer+1}")
            serial += 1
            lines.append(f"Flags = {flags}\nHeightOffset = 0")
            if poly in surfaces:
                lines.append(f"Surface = {surfaces[poly]}")
            else:
                # Collision-only polygons are absent from the render groups.
                lines.extend(f"Vertex{k} = {v}" for k, v in enumerate(indices))
            if (x, z) == (sx, sz):
                start = (col*256+128, height, row*256+128)
            if (x,z)==demo_tile:
                demo_start=(col*256+128,height,row*256+128)
    if start is None:
        raise ValueError("No spawn square")
    if demo_tile and demo_start is None:
        raise ValueError(f"No demo spawn square at {demo_tile}")
    return start, facing, "\n".join(lines), demo_start


def playable(archive, target, libraries, examples, titles, levels, music, progress):
    sounds = export_sounds(archive,target)
    sub, org, common = libraries["SUB"], libraries["ORG"], libraries["FIXE"]
    lily_models(archive, target, common, sub)
    retro_models(wad(archive,314), target, org)
    extra_models(archive,target,common,sub)
    jungle_models(archive,wad(archive,286)|wad(archive,287),target,libraries["JUN"],sounds)
    swamp_models(wad(archive,370),wad(archive,99),target,libraries["SWP"],common)
    cave_models(archive,wad(archive,140)|wad(archive,141)|wad(archive,142),target,libraries["CAV"],sounds)
    convert_models(archive, target, libraries)
    export_land(archive,target,libraries["SKY"])
    ids = {name: ident for ident, name in MAPS.items()}
    # The level select order differs from resource order in four zones.
    codes = [entry["scene"][:-4] for entry in levels]
    for index, (entry, code) in enumerate(zip(levels, codes)):
        progress(f"Exporting {code}")
        zone = code[:3]
        following = codes[index+1] if index+1 < len(codes) else ""
        if not following.startswith(zone) or zone == "JUN":
            following = ""
        title = code.replace("ORG", "Retro ") if zone == "ORG" else entry["name"]
        faces, pickups = write_level(
            archive, target, common, examples, sounds, ids[code], title, libraries[zone],
            wad(archive, LEVEL_WADS[code]), music[MUSIC[code]], titles.get(following),
            following+".ffs" if following else "", music[THEME_NAMES[zone].lower()+"_complete"],
            music["game_over"], "JUN2.ffs" if code=="JUN1" else "")
        entry.update(scene="maps/"+code+".ffs", faces=faces, pickups=pickups)


def map_groups(data):
    groups = u32(data,u32(data,80)+8)
    origin = struct.unpack_from("<3h",data,groups+4)
    columns,rows,width,depth = struct.unpack_from("<4H",data,groups+12)
    return dict(GROUP_ORIGIN=vector(origin), GROUP_COLUMNS=columns, GROUP_ROWS=rows,
                GROUP_WIDTH=width, GROUP_DEPTH=depth)


def write_level(archive,target,common,examples,sounds,ident,title,library,level,track,next_title,next_file="",ending="",game_over="",return_file=""):
    retro = MAPS[ident].startswith("ORG")
    jungle = MAPS[ident] in ("JUN1","JUN2")
    swamp = MAPS[ident].startswith("SWP")
    cave = MAPS[ident].startswith("CAV")
    revisit = MAPS[ident]=="JUN2"
    data = archive.raw(ident)
    mesh, surfaces = io.StringIO(), {}
    faces = geometry(archive, data, ident, library, mesh, surfaces)
    demo_tile,commands=recording(archive,MAPS[ident])
    spawn, facing, grid, demo_start = world(data, surfaces,demo_tile)
    general = u32(data, 76)
    camera = struct.unpack_from("<3h", data, general+24)
    target_offset = struct.unpack_from("<3h", data, general+32)
    lights = u32(data, u32(data, 80)+4)
    lighting = {}
    for i in range(u32(data,lights+4)):
        record = lights+8+i*40
        if data[record+4] == 1:
            lighting["AMBIENT"] = vector(data[record+8:record+11])
        if data[record+4] == 2:
            lighting["PARALLEL"] = vector(data[record+8:record+11])
            lighting["DIRECTION"] = vector(struct.unpack_from("<3h",data,record+20))
    pickups, light = pickup_records(archive, ident, common, sounds)
    lo,hi,decay=light or (2,6,0)
    scene = (examples/"lily.ffs").read_text("utf8")
    if MAPS[ident].startswith("SKY"):
        scene += "\n" + landscape(MAPS[ident]) + "\n"
    values = dict(lighting, GRID=grid, SPAWN=vector(spawn), YAW=facing*90, DISTANCE=math.hypot(*camera),
                  PITCH=math.degrees(math.atan2(-camera[1], -camera[2])),
                  TITLE=title, SECONDS=u16(data,general+12),
                  CAVE=str(bool(light)).lower(),MAX_RADIUS=hi,MIN_RADIUS=lo,DECAY=decay,
                  ENTITIES="\n".join(entities(data,level,wad(archive,99),sounds,retro,common,jungle,swamp,cave,MAPS[ident][:3])),
                  HUD="\n".join(hud(archive,target,common)))
    values.update(PATHS="\n".join(routes(data)), ZONES="\n".join(camera_zones(data)), SOURCE=vector(camera), TARGET=vector(target_offset))
    values.update(PICKUPS="".join(item for *_,item in pickups), TIP=common.image(67))
    # Frog_jump_shadow_textures indexes im_frog_shadow0, 1 and 2 in bmp_pointers.
    values.update(REST_IMAGE=common.image(1169), TAKEOFF_IMAGE=common.image(1167), RISE_IMAGE=common.image(1168))
    values["CONTACTS"] = "\n".join(contact_points(wad(archive,99)[110]))
    values["DRUM"] = sound_node(sounds,347,346,"Drum","drumload")
    values.update(map_groups(data))
    values["DEMO"] = demo(commands,demo_start,facing,examples)
    grid_header = u32(data,u32(data,80)+20)
    columns,rows = struct.unpack_from("<2H",data,grid_header+4)
    values["SLIDE_GRID"] = vector((columns*256,0,rows*256))
    values["SLIDE_SMOKE"] = common.image(1608)
    values["EXHAUST_BLEND"] = common.blend(67)
    values["SWAMP"] = str(swamp).lower()
    values["SLIDE_AUDIO"] = sound_node(sounds,326,323,"Slipping","slipping",enabled=swamp)
    values["PLAYER_RING"] = pop_ring(221,12,"0 4 0")
    # CAMERA.H CAMERA_FROG_START_SOURCE_OFS / TARGET_OFS.
    values["OPENING_CAMERA"] = camera_fields((200,-400,400),(0,100,0))
    values["CHECKPOINT_CAMERA"] = camera_fields((0,-1000,-100),(0,0,0))
    values["REWARDS"] = "\n".join(score_images(common))
    values["ANIMATOR_SETTINGS"] = animator_settings(MAPS[ident])
    # CreateFrog clears MR_ANIM_PART_DISPLAY on the croak sac.
    values["PARTS"] = "\n".join(
        f'object {i} 92 MeshPart {name}\nPart = "{name}"\nScale = 1\nVisible = {str(name != "Throat").lower()}'
        for i,name in enumerate(FROG_PARTS, 100))
    values["SAC"] = 100+FROG_PARTS.index("Throat")
    # tempopt.h starts at three of eight stages. sound.c halves the
    # integer stage before converting to the 0..127 CD mixer range.
    values.update(TRACK=track,MUSIC_GAIN=(127*3//8)/127,DAMPED_GAIN=(127//8)/(127*3//8))
    clips = [(29,"Call","croak"),(21,"Hop","hop"),(21,"SuperHop","super"),
             (24,"Slurp","slurp"),(24,"Gulp","gulp"),
             (140,"DeepWater","ground" if cave else "drown1"),(140,"Water","drown2"),
             (22,"GroundHit","ground"),(22,"Pop","explode"),
             (20,"Rescue","rescue",11 if retro else 10 if ident in (537,540) else 12),(20,"ExtraLife","extra_life"),
             (49,"ClockTick","tick"),(49,"ClockTock","tock"),(49,"TimeOut","timeout")]
    values["RIPPLE"] = common.sequence("ripple", [676,672,673,674,675,671], 2)
    values["BUBBLE"] = common.image(159)
    values["TIMEOUT"] = common.image(1103)
    # GameOverStartup selects the sound effects slider for XA playback.
    values["GAME_OVER_TRACK"] = game_over
    values["GAME_OVER_GAIN"] = (127*5//8)/127
    values["GAME_OVER_IMAGE"] = common.image(1131)
    values["GAME_OVER_SKIP"] = sound_node(sounds,333,330,"Skip","croak")
    values["HELP_LABELS"] = "\n".join(help_labels(common))
    values["FLOP_MOMENTUM"] = 14/16 if MAPS[ident]=="CAV3" else 0
    values["START_PANEL"] = "\n".join(start_panel(common,values["SECONDS"]))
    values["BONUS_PANEL"] = "\n".join(bonus_panel(common))
    values["RESULTS_PANEL"] = "\n".join(results_panel(common,next_title))
    values["NEXT_LEVEL"] = next_file
    values["THEME"] = THEME_NAMES[MAPS[ident][:3]]
    values["LEVEL_KEY"] = "JUN1" if revisit else MAPS[ident]
    values["RETURN_LEVEL"] = return_file
    values["INTRO_ENABLED"] = str(not revisit).lower()
    values["ZONE_END"] = str(not next_file).lower()
    values["FANFARE"] = sound_node(sounds,262,260,"Fanfare","complete")
    if not next_title or ident==540 or any(token in values["ENTITIES"] for token in ("$GoldFrog", "$GoldGlow")):
        values["RESULTS_PANEL"] += "\n"+"\n".join(gold_hud(common))
    if not next_title:
        values["FANFARE"] = (f'object 262 260 Sound Fanfare\nSoundGroup = @503\nFile = "{ending}"\nEnabled = true\n'
                             f'Looped = false\nVolume = {values["MUSIC_GAIN"]}\nPitch = 0')
    medium = [1665,1658,1659,1660,1661,1662,1666,1663,1664,1657]
    values.update({f"BONUS_DIGIT{i}": common.image(image) for i,image in enumerate(medium)})
    clips.extend([(160,"Count","tick"),(160,"Skip","croak")])
    clips.append((180,"Collect","extra_life"))
    clips.append((192,"LoseTime","extra_life",1))
    # GEN_FROG_STUNNED shares program 12 and pitch with GroundHit.
    clips.append((136,"Stunned","ground"))
    values["SOUNDS"] = "\n".join(sound_node(sounds,i,*clip) for i,clip in enumerate(clips,116))
    if not (retro or jungle or swamp or MAPS[ident].startswith("SUB")):
        values["AMBIENCE"] = ""
    elif swamp:
        values["AMBIENCE"] = "\n".join(swamp_ambience(data,sounds))
    elif jungle:
        scene+="\n"+"\n".join(temple(data,sounds))
        values["AMBIENCE"] = "\n".join(ambience(data,sounds,56,"jun_",water_only=True))
    else:
        values["AMBIENCE"] = "\n".join(ambience(data,sounds,17,"org_") if retro else ambience(data,sounds))
    values.update({f"DIGIT{i}": common.image(image) for i,image in enumerate(TIMER_DIGITS)})
    for script in examples.glob("*.lua"):
        values.setdefault(script.stem, script.read_text("utf8").strip())
    values["DIVE_RIPPLES"] = (
        "object 349 1 Script DiveRipples\nsource <<LUA\n$DiveRipples\nLUA\n"
        "object 350 349 IntValue DelayTicks\nValue = 4\n"
        "object 351 349 IntValue FrameTicks\nValue = 2"
        if "$Turtle\n" in values["ENTITIES"] or "$Hippo\n" in values["ENTITIES"] else "")
    # Some fields contain further template references. Match whole names
    # so a shorter script name cannot consume the prefix of a longer one.
    def expand(match):
        return re.sub(r"\$(\w+)",expand,str(values[match[1]]))
    scene = re.sub(r"\$(\w+)",expand,scene)
    path = "maps/" + MAPS[ident] + ".ffs"
    with (target/path).open("w",encoding="utf8",newline="\n") as output:
        output.write(expand_script_settings(scene+"\n"+mesh.getvalue()))
    return faces, len(pickups)
