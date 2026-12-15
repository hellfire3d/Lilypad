"""Original theme models and river hazards from formlib.C and ent_org.c."""
from struct import pack_into, unpack_from
from archive import u16, u32
from transforms import vector
from contacts import collision_bounds
from models import convert
from rigid import convert_rigid
from routes import runner
from sounds import sound_node

RETRO = {0:"bulldozer", 1:"blue_car", 2:"purple_car", 3:"small_log", 4:"medium_log",
         5:"large_log", 7:"lorry", 9:"red_truck", 10:"crocodile", 20:"turtle2", 21:"turtle3"}
HORNS = {0:"dozer", 1:"blue", 2:"purple", 7:"lorry", 9:"truck"}
ORG_FORMS = {3:295, 4:296, 5:297, 10:302, 20:308, 21:309}


def red_truck(level):
    # mapload.C MAPLOAD_INSERT_MODEL_HILITES moves vertex 1 of the
    # red truck and shares that point across both cars and the lorry.
    model=bytearray(level[301])
    vertex=u32(model,u32(model,28))+8
    x,y,z=unpack_from("<3h",model,vertex)
    offset=(x+0x20,y,z)
    pack_into("<3h",model,vertex,*offset)
    return model,offset


def retro_models(level, target, library):
    convert(level[298], target/"models"/"org"/"snake.fmd", library, ("Bite","Slither"))
    convert_rigid(level[304], target/"models"/"org"/"beaver.fmd", library, ("Swim","Bite"))
    convert_rigid(level[306], target/"models"/"org"/"croc_head.fmd", library, ("Snap",))
    convert(level[305], target/"models"/"org"/"baby.fmd", library, ("Hop","Complete"))
    for book,name in RETRO.items():
        index = ORG_FORMS.get(book,292+book)
        if book==10:
            convert_rigid(level[index], target/"models"/"org"/"crocodile.fmd", library, ("Swim","Snap"))
            continue
        model=red_truck(level)[0] if book==9 else level[index]
        convert(model, target/"models"/"org"/(name+".fmd"), library,
                ("Swim","Dive") if book in (20,21) else ())



def gold_hud(common):
    frames = list(range(1053,1060))
    for index,parent,x,y,speed in [(310,40,96,-20,2),(311,261,79,150,1)]:
        track = common.sequence(f"gold_{speed}",frames,speed)
        position = f"0 {x} 0 {y}" if parent == 40 else f"0.5 {x-184} 0.5 {y-120}"
        yield (f'object {index} {parent} ImageLabel GoldFrog\nPosition = {position}\nSize = 0 16 0 16\n'
               f'Visible = false\nImage = "{track}"\nBlendMode = "Normal"')
    w,h = common.headers[67][-2:]
    yield (f'object 312 40 ImageLabel GoldGlow\nPosition = 0 0 0 0\nAnchorPoint = 0.5 0.5\nSize = 0 {w} 0 {h}\n'
           f'Visible = false\nImage = "{common.image(67)}"\nColor = 20 20 20\nBlendMode = "Add"')


def wildlife(data,e,level,sounds):
    form,uid,book,flags = unpack_from("<4H",data,e)
    name = {6:"Snake",13:"Beaver",16:"LogSnake"}[book]
    beast = book==13
    yield f'object {20000+uid} 30 MeshEntity {name}'
    yield f'SourceId = {uid}\nModel = "org/{"beaver" if beast else "snake"}.fmd"'
    yield 'Scale = 1\nPitch = 0\nRoll = 0\nTint = 128 128 128'
    yield 'OverrideAmbient = false\nAmbient = 128 128 128'
    yield 'ResetOnDeath = false\nResetOnCheckpoint = false'
    yield f'Visible = {str(not (flags&3)).lower()}\nCollision = "Hazard"\nDeathAnimation = "Flop"'
    yield 'Playing = true\nLooped = true\nInterpolateAnimation = false'
    yield 'Animation = "Swim"' if beast else 'Animation = "Bite"'
    yield from collision_bounds(data,form,level[304 if beast else 298],book==6)
    if book==16:
        yield f'Position = {vector(unpack_from("<3i",data,e+44))}\nYaw = 0'
    else:
        yield from runner(data,e,flags)
    if beast:
        yield f'object {30000+uid} {20000+uid} Script Pursue'
        yield 'UseMapGroups = true'
        yield f'Enabled = true\nGapTicks = {u16(data,e+36)}\nBiteDistance = 262\nBiteTicks = 20'
        yield 'DiveTicks = 30\nDiveSpeed = 4\nRadiusPaddingSquared = 1000\nDiveAmbient = 64 64 192'
        yield 'SwimAction = "Swim"\nBiteAction = "Bite"\nBiteDeath = "Bitten"\nsource <<LUA\n$Beaver\nLUA'
        yield sound_node(sounds,50000+uid,30000+uid,"Splash","splash",radii=(1024,2048))
    else:
        yield f'object {30000+uid} {20000+uid} Script Snake'
        yield 'UseMapGroups = true'
        yield 'Enabled = true'
        if book==16:
            log,speed = unpack_from("<2H",data,e+56)
            yield f'Log = @{20000+log}\nSpeed = {speed}'
        yield 'source <<LUA\n$Snake\nLUA'
        yield sound_node(sounds,50000+uid,30000+uid,"Hiss","hiss",radii=(512,1024) if book==16 else (768,1536))
