"""Build 71 level resources from frogpsx.h, xalist.c and formlib.c."""
from struct import unpack_from

from archive import PICKUPS, u16, u32
from contacts import collision_bounds, form_squares, primitive_collision
from models import convert, wad
from rigid import convert_rigid
from routes import runner
from script_values import controller
from theme_scripts import behavior
from transforms import placement


THEME_NAMES = dict(SUB="Suburbia", ORG="Retro", CAV="Caves", JUN="Jungle",
                   DES="Desert", FOR="Forest", VOL="Volcano", SWP="Swamp", SKY="Sky")
LEVEL_WADS = {}
MUSIC = {}
# Resource order here, distinct from level-select order.
for zone, first, tracks in (
    ("CAV",140,"caves1 caves1 caves2"),
    ("DES",178,"desert2 desert1 desert2 desert2 desert1"),
    ("FOR",219,"jungle3 forest1"),
    ("JUN",286,"jungle1 jungle1"),
    ("ORG",312,"original1 original1 original2 original2 original2"),
    ("SWP",366,"sewer2 sewer2 sewer1 sewer2 sewer1"),
    ("SKY",397,"sky2 sky1 sky2 sky2"),
    ("SUB",456,"suburbia1 suburbia2 suburbia2 suburbia1 suburbia2"),
    ("VOL",487,"industrial2 industrial1 industrial2"),
):
    for number, track in enumerate(tracks.split(),1):
        code = zone + str((1,3,4)[number-1] if zone=="CAV" else number)
        LEVEL_WADS[code] = first + number - 1
        MUSIC[code] = track


# Form book index -> model resource and name. Special forms replace the
# default MOF at creation (the desert rocks and colour switches).
THEME_FORMS = {
    "DES": {
        0:(146,"Vulture"), 1:(147,"Lizard"), 2:(148,"BallCactus"), 3:(149,"Cactus"),
        4:(150,"Snake"), 5:(151,"Tumbleweed"), 6:(145,"FallingRock"), 10:(154,"Crack"),
        11:(155,"Beetle"), 12:(156,"Bison"), 22:(166,"BallCactus2"), 23:(167,"Cactus2"),
        28:(170,"Bird"), 35:(176,"Butterfly"), 36:(177,"CrocHead"), 37:(144,"RollingRock"),
    },
    "FOR": {1:(185,"Jay"), 4:(188,"Squirrel"), 5:(189,"Owl"), 7:(191,"Hive"),
            9:(193,"TreeStump"), 11:(195,"BreakingBranch"), 30:(214,"Hedgehog")},
    "SKY": {1:(373,"Jet"), 2:(374,"Biplane"), 4:(376,"Helicopter"), 5:(377,"Bird1"),
            6:(378,"Bird2"), 7:(379,"Bird3"), 8:(380,"Bird4"), 9:(381,"LittleBird"),
            11:(383,"RubberBalloon1"), 12:(384,"RubberBalloon2"), 13:(385,"HeliumBalloon"),
            19:(390,"Hawk"), 22:(392,"Flock"), 24:(394,"CloudPatch"), 25:(387,"Cloud"),
            26:(395,"Squadron"), 27:(396,"TriggerBalloon")},
    "VOL": {19:(478,"Platform1"), 20:(479,"Platform2"), 21:(480,"FallingPlatform"),
            22:(481,"Mechanism"), 23:(482,"FurnacePlatform"), 24:(483,"LavaSpray"),
            25:(484,"Spinner"), 26:(477,"Switch")},
    "SWP": {2:(331,"Rat"), 25:(352,"Squirt"), 31:(358,"MutantFish"), 32:(359,"ChemicalBarrel"),
            37:(363,"Crusher2"), 38:(364,"Press"), 39:(365,"Pelican")},
}
RUNNERS = {"DES":{0,1,4,5,11,12,28,35,37}, "FOR":{1,4,5,30}, "SKY":{1,2,5,6,7,8,9,22,25,26},
           "VOL":{19,20,24,25}, "SWP":{31,39}}
THICK = {"DES":{1}, "VOL":{19,20,21,25}, "SWP":{37}}
RESET = {"DES":{6,10,36}, "FOR":{11}, "SKY":{11,12,13,19,25,26,27},
         "VOL":{19,20,21,22,26}, "SWP":{38}}
NOISE = {"FOR":{36}, "VOL":{27,29}}


def convert_models(archive, target, libraries):
    for zone, table in THEME_FORMS.items():
        models = {}
        for code, index in LEVEL_WADS.items():
            if code.startswith(zone):
                models.update(wad(archive,index))
        for resource, name in table.values():
            data = models[resource]
            path = target/"models"/zone.lower()/(name.lower()+".fmd")
            if u32(data,8)&8:
                convert_rigid(data,path,libraries[zone])
            else:
                convert(data,path,libraries[zone])


def theme_entity(zone, data, e, level, general, sounds, squares):
    form, uid, book, flags = unpack_from("<4H",data,e)
    if book==0x8009 or book in NOISE.get(zone,()):
        return
    if book in (0x8010,0x8011):
        block = book==0x8010
        yield f'object {20000+uid} 30 MeshEntity CollisionBlock'
        yield f'SourceId = {uid}\nModel = "gen/{"waterfall" if block else "death_block"}.fmd"'
        yield 'StaticGroup = true\nVisible = true\nDisplayMesh = false\nScale = 1\nPitch = 0\nRoll = 0'
        yield from placement(data,e)
        yield from primitive_collision(general[107 if block else 108],uid)
        if block:
            yield from controller(uid,"Block",{},template="CollisionBlock")
        return
    resource, name = THEME_FORMS[zone][book]
    # Both rock types use the first WAD entry until the impact animation.
    if name=="FallingRock":
        resource = 144
    model = level[resource]
    parent = 20000+uid
    reset = str(book in RESET[zone]).lower()
    yield f'object {parent} 30 MeshEntity {name}'
    model_name = "rollingrock" if name=="FallingRock" else name.lower()
    yield f'SourceId = {uid}\nModel = "{zone.lower()}/{model_name}.fmd"'
    yield f'Visible = {str(not flags&1).lower()}\nScale = 1\nTint = 128 128 128\nPitch = 0\nRoll = 0'
    if flags&2:
        yield 'DisplayMesh = false'
    yield f'ResetOnDeath = {reset}\nResetOnCheckpoint = {reset}\nInterpolateAnimation = false'
    if book in RUNNERS[zone]:
        yield from runner(data,e,flags)
    else:
        yield 'StaticGroup = true'
        yield from placement(data,e,omit_identity=True)
    if u32(model,8)&8 or u32(model,56):
        start = 1 if name in ("Switch","Hawk") else 0
        yield f'Animation = "Action{start}"'
        if name in ("Crack","FallingPlatform","Switch","CrocHead"):
            yield 'Playing = false\nLooped = false'
        else:
            yield 'Playing = true\nLooped = true'
    if name=="Butterfly":
        yield f'Tongueable = true\nPauseOnGrab = false\nKind = "{PICKUPS[u16(data,e+36)]}"'
    shape = u32(data,u32(data,84)+8+form*4)
    volume = not u32(model,8)&8 and u32(model,44)
    has_form = bool(u16(data,shape))
    if has_form:
        thick = book in THICK.get(zone,())
        f,w,h = yield from collision_bounds(data,form,model,thick,include_radius=not volume)
        squares.extend(form_squares(data,f,w,h,parent,420000+len(squares)))
    if resource in (148,149,166,167,376):
        death = "Pop"
    elif resource in (146,147,150,155,170,177,185,188,214,331,358,378,390,483):
        death = "Flop"
    else:
        death = "Squished"
    if volume:
        for line in primitive_collision(model,uid,death):
            if has_form and name not in ("TriggerBalloon","Crusher2"):
                line = line.replace('Collision = "Trigger"', 'Collision = "Platform"')
            yield line
    elif has_form:
        yield f'Collision = "Platform"\nDeathAnimation = "{death}"'
    else:
        yield 'Collision = "None"'
    yield from behavior(name,uid,data,e,sounds)
