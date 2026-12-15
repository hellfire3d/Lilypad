"""Map forms, collision data and per-instance scripts for playable maps."""
import struct
from divers import diver
from patrols import dog, crocodile, guard, bonus_fly
from script_values import children, controller
from archive import PICKUPS, u16, u32
from transforms import placement, vector
from contacts import car_collision, collision_bounds, exhaust, form_squares
from retro import RETRO, HORNS, ORG_FORMS, red_truck, wildlife
from routes import runner
from sounds import sound_node
from suburbia import MODELS, STATIC, PASSIVE_MOVERS, SUB_FORMS, bird, mower, traffic, waterfall
from jungle import jungle_entity
from swamp import swamp_entity
from caves import cave_entity
from themes import theme_entity, THEME_FORMS


def turtle(uid, sounds, count, timing=None):
    yield 'Animation = "Swim"'
    yield from diver(uid, "Turtle", timing, count)
    for i,(name,key) in enumerate([("Thud","thud"),("Splash","splash1"),("Dive","dive"),("Surface","dive")],5):
        yield sound_node(sounds,i*10000+uid,30000+uid,name,key,radii=(512,1024) if name=="Dive" else None)


def pop_ring(ident, parent, inner):
    return (f'object {ident} {parent} Script DeathRing\nEnabled = true\n'
            'Duration = 30\nSpin = 128\nStartRadius = 20\nGrowth = 2\n'
            f'OuterColor = 8 0 0\nInnerColor = {inner}\nsource <<LUA\n$PopRing\nLUA')


def retro_bonus(data, e, level, sounds, common, general, squares):
    form, uid, book = struct.unpack_from("<3H",data,e)
    position = vector(struct.unpack_from("<3i",data,e+44))
    if book==15:
        yield f'object {20000+uid} 30 MeshEntity CrocHead'
        yield f'SourceId = {uid}\nPosition = {position}\nModel = "org/croc_head.fmd"'
        yield 'Scale = 1\nVisible = false\nYaw = 180\nPitch = 0\nRoll = 0\nTint = 128 128 128'
        yield 'Animation = "Snap"\nInterpolateAnimation = false\nLooped = true\nPlaying = true'
        yield 'ResetOnDeath = true\nResetOnCheckpoint = true\nCollision = "None"'
        f,w,h = yield from collision_bounds(data,form,level[306],True)
        squares.extend(form_squares(data,f,w,h,20000+uid,420000+len(squares)))
        yield from guard(uid,sounds)
        return
    if book==12:
        image = common.sequence("retro_fly",[82,85],1)
        yield f'object {10000+uid} 5 SpriteBillboard BonusFly'
        yield f'SourceId = {uid}\nPosition = {position}\nKind = "bonus_fly"'
        yield f'Image = "{image}"\nGlow = ""\nTint = 128 128 128\nScale = 8'
        yield 'Visible = false\nTongueable = true\nWorldSize = true'
        yield from bonus_fly(uid,sounds)
        return

    log, value = struct.unpack_from("<Hh",data,e+56)
    gold = book==24
    name,model,action = ("GoldFrog","gen/gold.fmd","Hop") if gold else ("BabyFrog","org/baby.fmd","Complete")
    yield f'object {20000+uid} 30 MeshEntity {name}'
    yield f'SourceId = {uid}\nPosition = {position}\nModel = "{model}"'
    yield 'Scale = 1\nVisible = false\nYaw = 0\nPitch = 0\nRoll = 0\nTint = 128 128 128'
    yield f'Animation = "{action}"\nInterpolateAnimation = false\nLooped = false\nPlaying = true'
    yield 'ResetOnDeath = true\nResetOnCheckpoint = true\nCollision = "Trigger"'
    yield from collision_bounds(data,form,general[109] if gold else level[305],False)
    yield f'object {30000+uid} {20000+uid} Script Ride'
    yield f'Enabled = true\nLog = @{20000+log}\nMapValue = {value}'
    yield 'UseMapGroups = true\nSearchPasses = 2\nWaitTicks = 30\nHopTicks = 6\nGravity = 16'
    yield 'LogHeight = 30\nHopAction = "Hop"'
    if not gold:
        yield 'CarryOffset = 0 -20 -20\nIdleAction = "Complete"\nRescuePoints = 500'
    yield 'source <<LUA\n$BabyFrog\nLUA'
    yield sound_node(sounds,50000+uid,30000+uid,"Hop","baby_hop",radii=(768,1536))
    if gold:
        yield from gold_collect(uid,sounds,11)
    else:
        yield pop_ring(60000+uid,20000+uid,"4 1 0")


def gold_glow(uid):
    return (f'object {770000+uid} {20000+uid} Script Glow\nEnabled = true\nTemplate = @312\n'
            'PulseStep = 256\nDepthOffset = -48\nsource <<LUA\n$GoldGlow\nLUA')


def gold_collect(uid,sounds,pitch,stationary=False):
    yield f'object {60000+uid} {20000+uid} Script Collect'
    yield 'Enabled = true\nPoints = 1000\nIcon = @310\nResultIcon = @311'
    if stationary:
        yield 'OnContact = true'
    yield 'TravelTicks = 30\nTargetY = 196\nsource <<LUA\n$GoldFrog\nLUA'
    yield gold_glow(uid)
    yield sound_node(sounds,70000+uid,60000+uid,"Chime","gold",pitch)
    if stationary:
        yield sound_node(sounds,50000+uid,60000+uid,"Reply","gold_croak",radii=(1792,7168))
    yield burst(uid,80000+uid)


def burst(uid,index):
    fields=dict(Duration=32,Speed=64,Lift=128,Gravity=5.6875,AngularAcceleration=(8,12,16),
                MaxScale=1.125,ShrinkTicks=16,Foreground=True,Interpolate=True)
    return "\n".join([f'object {index} {20000+uid} Script Burst\nEnabled = true\nsource <<LUA\n$Burst\nLUA',
                      *children(index,fields,11000000+uid*32)])


def entities(data, level, general, sounds, retro, common, jungle=False, swamp=False, cave=False, theme="SUB"):
    models = RETRO if retro else MODELS
    platforms = ORG_FORMS if retro else SUB_FORMS
    exhaust_offset = red_truck(level)[1] if retro else None
    squares = []
    bounds = {}
    entries = u32(data, 88)
    for i in range(u16(data, entries+8)):
        e = u32(data, entries+12+i*4)
        form, uid, book, flags = struct.unpack_from("<4H", data, e)
        checkpoint = 0x8000 <= book <= 0x8004
        if book==0x8014:
            yield f'object {20000+uid} 30 MeshEntity GoldFrog'
            yield f'SourceId = {uid}\nPitch = 0\nRoll = 0'
            yield from placement(data,e,omit_identity=True)
            yield 'Model = "gen/gold.fmd"\nAnimation = "LookAround"\nPlaying = true\nLooped = true'
            yield 'Scale = 1\nVisible = true\nInterpolateAnimation = false\nTint = 128 128 128'
            yield 'ResetOnDeath = true\nResetOnCheckpoint = true\nCollision = "Trigger"'
            yield from collision_bounds(data,form,general[109],False)
            yield from gold_collect(uid,sounds,10,True)
            continue
        if retro and book in (12,14,15,24):
            yield from retro_bonus(data,e,level,sounds,common,general,squares)
            continue
        if book==0x8015:
            yield from waterfall(data,e,uid,general)
            continue
        if book in (0x8012,0x8013):
            bounds[book] = struct.unpack_from("<3i",data,e+44)
            continue
        if not checkpoint and theme in THEME_FORMS and (not swamp or book in THEME_FORMS[theme] or book==0x8010):
            yield from theme_entity(theme,data,e,level,general,sounds,squares)
            continue
        if cave and not checkpoint:
            yield from cave_entity(data,e,level,general,sounds,squares,common)
            continue
        if swamp and not checkpoint:
            yield from swamp_entity(data,e,level,general,sounds,squares)
            if book==18:
                yield burst(uid,80000+uid)
            continue
        if jungle and not checkpoint:
            yield from jungle_entity(data,e,level,general,sounds,squares)
            if book==63:
                yield gold_glow(uid)
            if book==64:
                yield burst(uid,30000+uid)
            continue
        if retro and book in (6,13,16):
            yield from wildlife(data,e,level,sounds)
            continue
        if book not in models and not checkpoint:
            continue
        name = f"checkpoint{book-0x8000+1}" if checkpoint else models[book]
        parent = 31 if checkpoint else 30
        folder = "gen" if checkpoint else "org" if retro else "sub"
        yield f"object {20000+uid} {parent} MeshEntity {name.capitalize()}"
        yield "InterpolateAnimation = false\nPlaying = true\nLooped = true"
        # ENTSTRGenCreateCheckPoint sets the baby frogs' custom ambient.
        yield "Tint = 128 128 128"
        if cave and checkpoint:
            yield "FadeWithLight = true"
        yield "OverrideAmbient = true\nAmbient = 160 160 160" if checkpoint else "OverrideAmbient = false\nAmbient = 128 128 128"
        yield "Pitch = 0\nRoll = 0"
        yield f'SourceId = {uid}\nModel = "{folder}/{name}.fmd"\nScale = 1'
        if checkpoint or (not retro and book in STATIC):
            yield "StaticGroup = true"
        if not retro and not checkpoint and (book in STATIC or book in PASSIVE_MOVERS):
            yield "UseMapGroups = true"
        yield f"Visible = {'false' if flags & 3 else 'true'}"
        reset = str(checkpoint or (book in (20,21) if retro else book in (19,47,52))).lower()
        yield f"ResetOnDeath = {reset}\nResetOnCheckpoint = {reset}"
        # Spinning pads are dynamic entities with a matrix, without PATH_INFO.
        if not checkpoint and (retro or (book not in STATIC and book!=10)):
            yield from runner(data,e,flags)
        else:
            yield from placement(data,e,omit_identity=True)
        if book in platforms or checkpoint:
            model = general[101] if checkpoint else level[platforms[book]]
            thick = not checkpoint and (book!=10 if retro else book==10)
            f,width,depth = yield from collision_bounds(data,form,model,thick)
            collision = "Checkpoint" if checkpoint else "Platform"
            yield f'Collision = "{collision}"'
            if collision == "Platform":
                squares.extend(form_squares(data,f,width,depth,20000+uid,420000+len(squares)))
                yield "SoftLanding = false"
                spin = not retro and book == 10
                yield "NoCenterX = false"
                yield f"NoCenterZ = {str(retro and book in (3,4,5)).lower()}"
                yield f"NoEntityAngle = {str(spin).lower()}\nNoRotationSnapping = {str(spin).lower()}"
            if retro and book==10:
                yield 'Animation = "Swim"'
                yield from crocodile(uid,sounds,"snap")
            if not retro and book == 10:
                yield from controller(uid,"Spin",dict(AngularStep=32))
                yield sound_node(sounds,50000+uid,30000+uid,"Splash","splash1")
        elif retro and book in HORNS:
            lorry = book==7
            yield from car_collision(level[292+book],uid,2 if lorry else 4,384 if lorry else 256,
                                     exhaust_offset=exhaust_offset)
            yield sound_node(sounds,60000+uid,30000+uid,"Horn",HORNS[book])
            yield sound_node(sounds,70000+uid,30000+uid,"Impact","splat")
        elif not retro and book in (14,55,56,57):
            if book==14:
                # Trucks have a deadly form as well as the animated point/box test.
                f,width,depth=yield from collision_bounds(data,form,level[415],False,include_radius=False)
                squares.extend(form_squares(data,f,width,depth,20000+uid,420000+len(squares)))
            yield from traffic(book,uid,level,sounds)
        else:
            yield 'Collision = "None"'
        if checkpoint:
            yield f'Slot = {book-0x8000+1}\nAnimation = "Action0"'
            fields=dict(IdleAction="Action0",ReplyAction="Action1",JumpAction="Action2",
                        JumpRange=512,JumpChance=10)
            yield from controller(uid,"Checkpoint",fields)
            yield sound_node(sounds,50000+uid,30000+uid,"Reply","baby",radii=(1792,7168))
            yield burst(uid,60000+uid)
        if book in (18,28,29,30,32,33,47):
            yield 'Animation = "Action0"'
        if not retro and book in (30,32,33):
            # ENTLIB.H ENTSTR_BUTTERFLY.et_type follows PATH_INFO.
            reward = u16(data,e+36)
            yield f'Tongueable = true\nPauseOnGrab = false\nKind = "{PICKUPS[reward]}"'
        if not retro and book in (18,47):
            yield from bird(book,uid,sounds)
        if not retro and book==19:
            yield from mower(uid,sounds)
            yield from exhaust(level[420],uid)
        if (retro and book in (3,4,5)) or (not retro and book==0):
            yield f'object {30000+uid} {20000+uid} Script Landing\nUseMapGroups = true\nsource <<LUA\n$Landing\nLUA'
            yield sound_node(sounds,50000+uid,30000+uid,"Splash","splash")
        if retro:
            if book in (20,21):
                yield from turtle(uid,sounds,book-18,struct.unpack_from("<3I",data,e+36))
            continue
        if book == 1:
            yield from turtle(uid,sounds,1)
        if book == 20:
            yield from dog(uid,sounds,u32(data,e+36))
    yield from squares
    if 0x8012 in bounds and 0x8013 in bounds:
        yield "object 220 1 Script LevelBounds\nEnabled = true\nEntities = @30"
        yield f"TopLeft = {vector(bounds[0x8012])}\nBottomRight = {vector(bounds[0x8013])}"
        yield "FadeShift = 2\nsource <<LUA\n$LevelBounds\nLUA"
