"""Build 71 cave forms and their level-local behavior scripts."""
from struct import unpack_from
from transforms import placement
from contacts import collision_bounds, form_squares, primitive_collision
from models import convert
from rigid import convert_rigid
from routes import runner
from sounds import export_bank, sound_node


def cave_models(archive,level,target,library,sounds):
    sounds.update(export_bank(archive,target,"cav",554,{"spider":(10,60,120),"glow_worm":(12,60,100),
                                                        "vampire_bat":(11,60,120)}))
    convert_rigid(level[125],target/"models"/"cav"/"spider.fmd",library,("Walk",))
    convert(level[131],target/"models"/"cav"/"vampire_bat.fmd",library,("Fly",))
    convert(level[135],target/"models"/"cav"/"snail.fmd",library,("Crawl",))


def cave_entity(data,e,level,general,sounds,squares,common):
    form,uid,book,flags=unpack_from("<4H",data,e)
    if book==1:
        image=common.sequence("firefly",common.archive.pickups[8][3],2)
        yield f'object {20000+uid} 5 SpriteBillboard Firefly'
        yield f'SourceId = {uid}\nKind = "firefly"\nImage = "{image}"\nGlow = ""'
        yield 'ImageTick = 0\nImageStep = 0'
        yield 'Tint = 128 128 128\nScale = 4\nWorldSize = true\nTongueable = true\nPauseOnGrab = false'
        yield f'Visible = {str(not flags&1).lower()}'
        yield from runner(data,e,flags)
        yield f'object {30000+uid} {20000+uid} Script Firefly'
        yield 'Enabled = true\nUseMapGroups = true\nPoints = 250\nLight = 8\nsource <<LUA\n$Firefly\nLUA'
    elif book==0x8016:
        yield f'object {20000+uid} 30 MeshEntity FallBlock'
        yield f'SourceId = {uid}\nPitch = 0\nRoll = 0'
        yield from placement(data,e,omit_identity=True)
        yield 'Model = "gen/waterfall.fmd"\nVisible = true\nDisplayMesh = false\nStaticGroup = true\nScale = 1'
        yield from primitive_collision(general[107],uid)
        yield f'object {30000+uid} {20000+uid} Script Fall'
        yield 'Enabled = true\nsource <<LUA\n$FallBlock\nLUA'
    elif book in (2,9,14):
        name,model,action={2:("Spider",125,"Walk"),9:("VampireBat",131,"Fly"),14:("Snail",135,"Crawl")}[book]
        file="vampire_bat" if book==9 else name.lower()
        yield f'object {20000+uid} 30 MeshEntity {name}'
        yield f'SourceId = {uid}\nModel = "cav/{file}.fmd"\nScale = 1\nPitch = 0\nRoll = 0'
        yield 'Visible = true\nTint = 128 128 128\nFadeWithLight = true'
        yield f'Animation = "{action}"\nPlaying = true\nLooped = true\nInterpolateAnimation = false'
        if book==14:
            yield 'StaticGroup = true\nPosition = 0 0 0\nYaw = 0'
        else:
            yield from runner(data,e,flags)
        f,w,h=yield from collision_bounds(data,form,level[model],book==2)
        squares.extend(form_squares(data,f,w,h,20000+uid,420000+len(squares)))
        yield 'Collision = "Platform"\nDeathAnimation = "Flop"\nSoftLanding = false'
        yield 'NoCenterX = false\nNoCenterZ = false\nNoEntityAngle = false\nNoRotationSnapping = false'
        if book==14:
            yield f'object {30000+uid} {20000+uid} Script AuthoredPath'
            yield 'Enabled = true\nUseAuthoredPath = false\nUseMapGroups = true'
            yield from runner(data,e,flags)
            yield 'source <<LUA\n$CaveSnail\nLUA'
            return
        if book==9:
            yield f'object {30000+uid} {20000+uid} Script VampireBat'
            yield 'Enabled = true\nUseMapGroups = true\nChance = 2\nWaitTicks = 10'
            yield 'Threshold = 20\nSoundOffset = 0 0 256\nsource <<LUA\n$VampireBat\nLUA'
            yield sound_node(sounds,50000+uid,30000+uid,"Call","vampire_bat")
            return
        yield f'object {30000+uid} {20000+uid} Script Spider'
        yield 'Enabled = true\nUseMapGroups = true\nMinPitch = 48\nMaxPitch = 84'
        yield 'PitchStep = 8\nPitchDivisor = 128\nMidPitch = 64\nsource <<LUA\n$Spider\nLUA'
        yield sound_node(sounds,50000+uid,30000+uid,"Steps","spider",radii=(1024,2048))
