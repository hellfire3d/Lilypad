"""Swamp form book entries and script registers used by Reservoir Frogs."""
from struct import unpack_from
from archive import u16, u32
from transforms import placement, vector
from contacts import collision_bounds, form_squares, primitive_collision
from models import convert
from rigid import convert_rigid
from routes import runner
from sounds import sound_node
from script_values import controller

FORMS = {0:("OilDrum",329),5:("Newspaper",333),9:("Raccoon",336),
         18:("NuclearBarrel",345),23:("Crusher",350),24:("Weir",351),30:("Slug",357)}
NOISE = {40:("Flume","flume"),41:("Weir","weir"),42:("RecycleBin","recycle")}


def swamp_models(level,general,target,library,common):
    convert(general[108],target/"models/gen/death_block.fmd",common)
    for book,(name,index) in FORMS.items():
        path=target/"models/swp"/(name.lower()+".fmd")
        if book==9:
            convert_rigid(level[index],path,library)
        else:
            convert(level[index],path,library,("Normal","Curvy") if book==30 else ())


def swamp_ambience(data,sounds):
    entries=u32(data,88)
    for i in range(u16(data,entries+8)):
        e=u32(data,entries+12+i*4)
        uid,book=unpack_from("<2H",data,e+2)
        if book not in NOISE:
            continue
        label,key=NOISE[book]
        radii=unpack_from("<2I",data,e+56)
        yield sound_node(sounds,20000+uid,210,label,key,radii=radii)
        yield f'Position = {vector(unpack_from("<3i",data,e+44))}\nSourceId = {uid}'


def swamp_entity(data,e,level,general,sounds,squares):
    form,uid,book,flags=unpack_from("<4H",data,e)
    parent,script=20000+uid,30000+uid
    if book==0x8009 or book in NOISE:
        return
    if book==0x8011:
        yield f'object {parent} 30 MeshEntity DeathBlock'
        yield f'SourceId = {uid}\nModel = "gen/death_block.fmd"\nStaticGroup = true'
        yield 'Visible = true\nDisplayMesh = false\nScale = 1\nPitch = 0\nRoll = 0'
        yield from placement(data,e)
        yield from primitive_collision(general[108],uid)
        return
    name,index=FORMS[book]
    reset=str(book in (0,5,18,30)).lower()
    yield f'object {parent} 30 MeshEntity {name}'
    yield f'SourceId = {uid}\nModel = "swp/{name.lower()}.fmd"\nScale = 1'
    yield f'Visible = {str(not flags&3).lower()}\nTint = 128 128 128\nPitch = 0'
    yield f'ResetOnDeath = {reset}\nResetOnCheckpoint = {reset}'
    yield 'InterpolateAnimation = false\nPlaying = true\nLooped = true'
    if book==24:
        # ENTSTRSwpCreateWeir overwrites the MAP rotation with a quarter turn.
        yield f'Position = {vector(unpack_from("<3i",data,e+44))}\nYaw = 0\nRoll = 90\nCollision = "None"'
        yield from controller(uid,"Rotate",dict(AngularStep=32),template="Weir")
        return
    yield 'Roll = 0'
    if book==23:
        yield from placement(data,e)
    else:
        yield from runner(data,e,flags)
    f,w,h=yield from collision_bounds(data,form,level[index],book in (5,23),include_radius=book!=23)
    squares.extend(form_squares(data,f,w,h,parent,420000+len(squares)))
    if book==23:
        speed,distance,direction,delay=unpack_from("<4h",data,e+56)
        yield from primitive_collision(level[index],uid)
        motion=dict(Speed=speed,Distance=distance,Direction=direction,DelayTicks=delay)
        impact=dict(Ticks=6,Cooldown=5,SlideCooldown=4)
        yield from controller(uid,"Crush",dict(Motion=motion,Impact=impact),template="Crusher")
        yield sound_node(sounds,50000+uid,script,"Motor","crusher",radii=(768,1280))
        return
    yield 'Collision = "Platform"\nSoftLanding = false\nNoCenterX = false\nNoCenterZ = false'
    yield 'NoEntityAngle = false\nNoRotationSnapping = false'
    if book==30:
        action="Curvy" if u16(data,e+36)==1 else "Normal"
        yield f'Animation = "{action}"\nDeathAnimation = "Flop"'
        yield from controller(uid,"Crawl",dict(WaitTicks=20),template="Slug")
        yield sound_node(sounds,50000+uid,script,"Move","snail",radii=(1024,1536))
    elif book==18:
        tiles,ticks=unpack_from("<2I",data,e+36)
        yield from controller(uid,"Eject",dict(Tiles=tiles,Ticks=ticks),template="NuclearBarrel")
        yield sound_node(sounds,50000+uid,script,"Geiger","geiger",radii=(512,1536))
        yield sound_node(sounds,60000+uid,script,"Explode","barrel_pop")
    else:
        if book==9:
            yield 'Animation = "Action0"'
        yield f'object {script} {parent} Script Landing\nEnabled = true\nsource <<LUA\n$SwampLanding\nLUA'
        key={0:"hollow",5:"splash1",9:"rat"}[book]
        yield sound_node(sounds,50000+uid,script,"Impact",key)
        if book==9:
            yield sound_node(sounds,60000+uid,script,"Splash","splash")
