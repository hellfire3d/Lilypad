"""Decode the per-instance parameters following the matrix or PATH_INFO."""
from struct import unpack_from

from archive import u16, u32
from script_values import Reference, controller
from sounds import sound_node


def behavior(name, uid, data, e, sounds):
    pos = e + 56
    if name=="Hive":
        radius,speed = unpack_from("<2i",data,pos)
        yield from controller(uid,"Swarm",dict(ReleaseDistance=radius,Speed=speed,Image="for/img32.png"))
    elif name in ("Tumbleweed","RollingRock"):
        yield from controller(uid,"Roll",dict(Bounce=name=="Tumbleweed",Step=96 if name=="Tumbleweed" else 64),
                              template="DesertRoll")
    elif name in ("Switch","TriggerBalloon"):
        mode, color, *ids = unpack_from("<HH10h",data,pos)
        targets = {f"Target{i}":Reference(20000+t) for i,t in enumerate(ids,1) if t!=-1}
        yield from controller(uid,"Activate",dict(Mode=mode,Targets=targets,Cooldown=6),template="PlatformSwitch")
    elif name in ("Mechanism","FurnacePlatform","Helicopter","ChemicalBarrel"):
        initial = top = bottom = 0
        if name=="Helicopter":
            distance, down = unpack_from("<2I",data,pos)
            up = down
        elif name=="ChemicalBarrel":
            initial = u32(data,pos)
            distance = 288
            down = up = 8 << 8
        else:
            bottom,down,top,up,distance,initial = unpack_from("<6i",data,pos)
            if initial==65535:
                initial = 0
        settings = dict(InitialDelay=initial,TopDelay=top,BottomDelay=bottom,Distance=distance,
                        DownSpeed=down,UpSpeed=up,CrushAtTop=name=="Mechanism",
                        DrownAtBottom=name in ("FurnacePlatform","ChemicalBarrel"))
        yield from controller(uid,"VerticalCycle",settings)
    elif name in ("FallingPlatform","Crack","BreakingBranch"):
        delay,hits = unpack_from("<2H",data,pos)
        if name=="BreakingBranch":
            fields = dict(Hits=1,FallDelay=delay,Gravity=4)
        else:
            fields = dict(Hits=hits,FallDelay=delay,FallAction="Action0")
        yield from controller(uid,"Collapse",fields,template="RopeBridge")
    elif name in ("RubberBalloon1","RubberBalloon2","HeliumBalloon"):
        helium = name=="HeliumBalloon"
        yield from controller(uid,"Balloon",dict(Helium=helium,Speed=16,Distance=1536 if helium else 1024))
    elif name=="Hawk":
        speed,radius = unpack_from("<2I",data,pos)
        yield from controller(uid,"HomingBird",dict(Speed=speed,Radius=radius))
    elif name=="Spinner":
        yield from controller(uid,"Spin",dict(Step=128),template="Spinner")
    elif name=="FallingRock":
        delay,count = unpack_from("<HB",data,e+200)
        fields = dict(DelayTicks=delay,Bounces=count,Impact="des/fallingrock.fmd")
        for i in range(count):
            x,y,z,ticks = unpack_from("<3h2xH",data,pos+12*i)
            fields[f"Target{i+1}"] = (x//256*256+128,y,z//256*256+128)
            fields[f"Ticks{i+1}"] = ticks
        yield from controller(uid,name,fields)
    elif name=="CrocHead":
        height,speed,wait,pause,snap,delay = unpack_from("<6H",data,pos)
        yield from controller(uid,"Snap",dict(Height=height,Speed=speed,Wait=wait,Pause=pause,
                                               Bites=bool(snap),Submerged=delay),template="DesertCroc")
    elif name in ("Press","Crusher2"):
        speed,distance,direction,delay = unpack_from("<4h",data,pos)
        motion = dict(Speed=speed,Distance=distance,Direction=direction,DelayTicks=delay)
        if name=="Press":
            yield from controller(uid,"Press",motion)
        else:
            impact = dict(Ticks=6,Cooldown=5,SlideCooldown=4)
            yield from controller(uid,"Crush",dict(Motion=motion,Impact=impact),template="Crusher")
            yield sound_node(sounds,50000+uid,30000+uid,"Motor","crusher",radii=(768,1280))
    elif name=="Squirt":
        delay,ticks,x,y,z = unpack_from("<5h",data,pos)
        yield from controller(uid,"Squirt",dict(DelayTicks=delay,DropTime=ticks,Target=(x,y,z)))
    elif name=="Rat":
        fields = dict(Speed=u16(data,pos))
        for i,key in enumerate(("Start","RunStart","RunEnd","Finish")):
            fields[key] = unpack_from("<3h",data,pos+4+i*8)
        yield from controller(uid,"Rat",fields)
