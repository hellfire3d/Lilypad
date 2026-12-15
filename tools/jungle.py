"""Tropical Trouble. Form_library_jun and the Build 71 Jungle WAD."""
from struct import unpack_from
from divers import diver
from patrols import crocodile
from archive import PICKUPS, u16, u32
from transforms import placement, vector
from contacts import collision_bounds, form_squares, primitive_collision
from models import convert
from rigid import convert_rigid
from routes import runner
from sounds import export_bank, sound_node


# Form book to resource, material folder stem and action names.
MODELS = {
    13:(239,"bird2",("Fly",)), 14:(240,"boar",("Action0","Action1","Action2")),
    17:(243,"eel",("Action0","Action1","Action2")), 19:(245,"humbird",("Fly",)),
    21:(247,"parrot",("Fly",)), 22:(248,"parrot2",("Fly",)), 43:(268,"toucan",("Fly",)),
    15:(241,"butterfly",("Fly",)), 20:(246,"monkey",("Move",)),
    24:(250,"porcupine",()), 25:(251,"plant",("Snap",)),
    26:(252,"piranha",("Swim",)), 27:(253,"rhino",("Run",)),
    28:(233,"scorpion",("Walk",)), 35:(260,"treefat",()), 37:(262,"tree3",()),
    45:(270,"log",()), 46:(271,"ropebridge",("Fall",)),
    47:(272,"crocodile",("Swim","Snap")), 48:(273,"hippo",("Swim",)),
    56:(281,"mushroom",("Bounce",)), 59:(282,"door",()), 61:(283,"plinth",()),
    62:(282,"door",()), 64:(284,"stonefrog",())
}
VOICES = {"plant":(7,72,120),"croc":(7,60,120),"hippo":(8,60,120),
          "chat":(9,60,120),"scream":(10,60,120),"growl":(11,60,120),
          "scorpion":(12,60,120),"jun_water":(13,60,120),"rumble":(17,60,127),
          "stone":(16,64,127),"shatter":(14,60,120)}

# jun_plinth_table starts with MOF 58, then uses WAD slots 0 through 6.
PLINTHS = (283,225,226,227,228,229,230,231)
THEMES = ("Retro","Suburbia","Forest","Volcano","Caves","Sky","Swamp","Desert")
# Jun_outro_gold_frog_jumps in ent_jun.c, in plinth order.
ROUTES = ("ENNNNNNEENNN","ENNNNEENNN","ENNEENNN","EEENNN",
          "WWWNNN","WNNWWNNN","WNNNNWWNNN","WNNNNNNWWNNN")


def jungle_models(archive,level,target,library,sounds):
    sounds.update(export_bank(archive,target,"jun",560,VOICES))
    for index,name,actions in dict.fromkeys(MODELS.values()):
        source=level[index]
        writer=convert_rigid if source[:2] in (b"11",b"12") else convert
        writer(source,target/"models"/"jun"/(name+".fmd"),library,actions)
    for index,theme in zip(PLINTHS[1:],THEMES[1:]):
        convert(level[index],target/"models"/"jun"/f"plinth_{theme.lower()}.fmd",library,())


def behaviour(data,e,book,uid,sounds):
    parent=30000+uid
    def clip(slot,label,key,radii=None):
        return sound_node(sounds,slot*10000+uid,parent,label,key,radii=radii)
    def script(name,properties):
        return (f'object {parent} {20000+uid} Script {name}\nEnabled = true\n'
                f'{properties}\nsource <<LUA\n${name}\nLUA')
    if book==25:
        delay,recovery=unpack_from("<2h",data,e+56)
        yield script("SnapPlant",f'HitDistance = 356\nSnapTicks = {delay}\nRecoveryTicks = {recovery}\n'
                     'SnapAction = "Snap"\nSoundDelay = 15\nSoundThreshold = 30')
        yield clip(5,"Snap","plant")
    elif book==46:
        delay,hits=unpack_from("<2H",data,e+56)
        yield script("RopeBridge",f'Hits = {hits}\nFallDelay = {delay}\nFallAction = "Fall"')
    elif book==47:
        yield from crocodile(uid,sounds,"croc")
    elif book==48:
        yield from diver(uid, "Hippo", unpack_from("<3I",data,e+36))
        yield clip(5,"Call","hippo")
    elif book in (20,26,27,28):
        fields={20:'CallChance = 4\nCallThreshold = 32\nWaitTicks = 20',
                26:'WaterTint = 64 96 160\nWaterAmbient = 64 64 208\nAirAmbient = 64 64 64',
                27:'CallChance = 4\nCallThreshold = 32\nWaitTicks = 20',28:''}
        yield script("JungleWildlife",fields[book])
        if book==20:
            yield clip(5,"Call","chat")
            yield clip(6,"Scream","scream")
        elif book==27:
            yield clip(5,"Call","growl")
            yield clip(6,"Moving","rumble",(1024,2048))
            yield clip(7,"Impact","splat")
        elif book==28:
            yield clip(5,"Moving","scorpion",(512,1536))


def jungle_entity(data,e,level,general,sounds,squares):
    form,uid,book,flags=unpack_from("<4H",data,e)
    if book not in MODELS and book!=63:
        return
    visible=not flags & 3
    if book==63:
        slot=u16(data,e+56)
        visible=visible and slot==8
        name="CenterFrog" if slot==8 else THEMES[slot]+"GoldFrog"
        model,actions="gen/gold",("Excited" if visible else "Backflip",)
    else:
        index,name,actions=MODELS[book]
        model="jun/"+name
        name={62:"GoldDoor",64:"StoneFrog"}.get(book,name.capitalize())
        if book in (61,64):
            slot=u16(data,e+56)
            name=THEMES[slot]+name
            if book==61 and slot:
                model+="_"+THEMES[slot].lower()
    yield f'object {20000+uid} 30 MeshEntity {name}'
    yield f'SourceId = {uid}\nModel = "{model}.fmd"\nScale = 1\nTint = 128 128 128'
    yield f'Visible = {str(visible).lower()}\nInterpolateAnimation = false'
    reset=str(book in (25,45,46,47,48)).lower()
    yield f'ResetOnDeath = {reset}\nResetOnCheckpoint = {reset}'
    if actions:
        yield f'Animation = "{actions[0]}"\nPlaying = {str(book not in (25,46) and (book!=63 or visible)).lower()}'
        yield f'Looped = {str(book not in (46,56)).lower()}'
    if book in (13,14,15,17,19,20,21,22,24,26,27,28,43,45,47,48):
        yield 'Pitch = 0\nRoll = 0'
        yield from runner(data,e,flags)
    else:
        yield from placement(data,e)
        yield 'Pitch = 0\nRoll = 0'
        if book in (35,37,56):
            yield 'StaticGroup = true'
    if book==15:
        yield f'Tongueable = true\nKind = "{PICKUPS[u16(data,e+36)]}"'
    if book in (25,28):
        yield from primitive_collision(level[index],uid,"Flop" if book==28 else "Squished")
    elif book in (59,62):
        yield from primitive_collision(level[index],uid)
        yield f'object {30000+uid} {20000+uid} Script Repel\nEnabled = true\nTicks = 6\nsource <<LUA\n$Repel\nLUA'
    elif book==63 and visible:
        yield 'Collision = "Trigger"'
        yield from collision_bounds(data,form,general[109],False)
    elif book in (13,14,17,20,24,26,27,35,45,46,47,48,56):
        f,w,h=yield from collision_bounds(data,form,level[index],False)
        squares.extend(form_squares(data,f,w,h,20000+uid,420000+len(squares)))
        yield 'Collision = "Platform"\nSoftLanding = false\nNoCenterX = false\nNoCenterZ = false'
        yield 'NoEntityAngle = false\nNoRotationSnapping = false'
        if book==17:
            yield 'DeathAnimation = "Flop"'
    else:
        yield 'Collision = "None"'
    yield from behaviour(data,e,book,uid,sounds)


def temple(data,sounds):
    entries=u32(data,88)
    actors={}
    for i in range(u16(data,entries+8)):
        e=u32(data,entries+12+i*4)
        _,uid,book,_=unpack_from("<4H",data,e)
        if book==58:
            targets=list(unpack_from("<3h2xI",data,e+56+12*j) for j in range(11))
        elif book in (59,61,62,63,64):
            slot=u16(data,e+56) if book in (61,63,64) else 0
            actors[book,slot]=20000+uid
    yield 'object 760000 1 Script Temple\nEnabled = true'
    if (59,0) in actors:
        yield f'Door = @{actors[59,0]}'
    yield f'GoldDoor = @{actors[62,0]}\nCenterFrog = @{actors[63,8]}'
    yield 'DoorDelay = 60\nDoorTicks = 60\nDoorStep = 10\nDoorShake = 64\nShakeFrequency = 32768'
    yield 'HopTicks = 6\nGoldDelay = 30\nTravelTicks = 30\nRaiseTicks = 60\nRaiseDistance = 512\nRaiseShake = 32'
    for i,name in ((0,"Entrance"),(9,"Exit"),(10,"Portal")):
        yield f'{name} = {vector(targets[i][:3])}\n{name}MapTime = {targets[i][3]}'
    yield 'source <<LUA\n$Temple\nLUA'
    yield sound_node(sounds,760001,760000,"Rumble","stone")
    yield sound_node(sounds,760002,760000,"Shatter","shatter")
    yield 'object 760003 760000 Script ExitSequence\nEnabled = true\nFade = @760004'
    yield 'FadeTicks = 30\nHoldTicks = 60\nCreditsLevel = ""\nOutroLevel = ""'
    yield 'CenterRoute = "SSEENNNNWWNNN"\nPlayerRoute = "ENNWWWWSSWWW"'
    yield 'Action = "Hop"\nFinalHopTicks = 12\nsource <<LUA\n$TempleExit\nLUA'
    yield 'object 760004 39 ScreenGui TempleFade\nReferenceSize = 460 300\nEnabled = false'
    yield ('object 760005 760004 Frame Curtain\nPosition = 0 0 0 0\nSize = 1 0 1 0\n'
           'BlendMode = "Subtract"\nColor = 0 0 0\nVisible = true')
    for i,theme in enumerate(THEMES):
        yield f'object {760010+i} 760000 Script {theme}\nEnabled = true\nTheme = "{theme}"\nCollected = false'
        yield f'Plinth = @{actors[61,i]}\nStone = @{actors[64,i]}\nGold = @{actors[63,i]}'
        yield f'Target = {vector(targets[i+1][:3])}\nMapTime = {targets[i+1][3]}'
        yield f'Route = "{ROUTES[i]}"\nAction = "Excited"\nsource <<LUA\n$Reveal\nLUA'
