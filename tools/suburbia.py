"""Suburbia form book and theme-specific scripts, US Build 71."""
from script_values import children, controller
from transforms import placement
from contacts import primitive_collision, car_collision
from models import convert, wad
from rigid import convert_rigid
from sounds import sound_node

MODELS = {0:"log", 1:"turtle", 7:"kennel", 9:"lily", 10:"pad", 12:"pad",
          14:"truck", 18:"swan", 19:"mower", 20:"dog", 25:"bullrush", 28:"fish1",
          29:"fish", 30:"butterfly", 32:"butterfly2", 33:"butterfly3",
          40:"treefat2", 45:"tree4", 46:"shed",
          47:"bird", 52:"cloud", 55:"orange", 56:"purple", 57:"blue"}
STATIC = {7,9,12,25,40,45,46}
# Moving forms without a controller of their own. Their path runners
# survive outside the camera groups, but the live meshes do not.
PASSIVE_MOVERS = {28,29,30,32,33,52}
SUB_FORMS = {0:402, 1:403, 10:412, 12:412, 18:419, 19:420, 20:421, 47:447, 52:452}


def extra_models(archive,target,common,sub):
    root=target/"models"
    convert(wad(archive,99)[107],root/"gen/waterfall.fmd",common)
    falls,mania=wad(archive,457),wad(archive,458)
    convert_rigid(falls[419],root/"sub/swan.fmd",sub)
    convert(wad(archive,459)[445],root/"sub/tree4.fmd",sub)
    convert(wad(archive,460)[440],root/"sub/treefat2.fmd",sub)
    for level,book,index in ((falls,14,415),(falls,19,420),(falls,28,429),(falls,52,452),
                             (mania,32,432),(mania,33,433),(mania,46,446)):
        convert(level[index],root/"sub"/(MODELS[book]+".fmd"),sub)


def waterfall(data,e,uid,general):
    yield f'object {20000+uid} 30 MeshEntity Waterfall'
    yield f'SourceId = {uid}\nModel = "gen/waterfall.fmd"'
    yield from placement(data,e,omit_identity=True)
    yield 'Pitch = 0\nRoll = 0\nScale = 1\nVisible = true\nDisplayMesh = false\nStaticGroup = true'
    yield from primitive_collision(general[107],uid)
    yield f'object {30000+uid} {20000+uid} Script Dismount'
    yield 'FallAction = "Freefall"\nsource <<LUA\n$Waterfall\nLUA'


def traffic(book,uid,level,sounds):
    truck=book==14
    yield from car_collision(level[415 if truck else 453+book-55],uid,engine=not truck)
    if not truck:
        yield sound_node(sounds,50000+uid,30000+uid,"Engine","road",radii=(512,1024))
    yield sound_node(sounds,60000+uid,30000+uid,"Horn","truck_horn" if truck else "horn")
    yield sound_node(sounds,70000+uid,30000+uid,"Impact","splat")


def bird(book,uid,sounds):
    pelican=book==47
    yield 'UseMapGroups = true'
    yield f'object {30000+uid} {20000+uid} Script BirdCall'
    yield 'Enabled = true\nsource <<LUA\n$BirdCall\nLUA'
    fields=dict(Chance=4,WaitTicks=10,Threshold=30 if pelican else 20,
                CallOffset=(0,0,128 if pelican else 256))
    yield from children(30000+uid,fields,5000000+uid*32)
    if pelican:
        yield sound_node(sounds,50000+uid,30000+uid,"Flap","wing",radii=(1024,2048))
    yield sound_node(sounds,60000+uid,30000+uid,"Call","pelican" if pelican else "swan")


def mower(uid,sounds):
    yield 'Animation = "Action0"'
    yield 'UseMapGroups = true'
    yield 'DeathAnimation = "Mown"'
    yield from controller(uid,"Mowing",dict(BladeOffset=(0,0,128)),template="Mower")
    yield sound_node(sounds,50000+uid,30000+uid,"Engine","mower",radii=(512,1536))
    yield sound_node(sounds,60000+uid,30000+uid,"Chop","mowed")
