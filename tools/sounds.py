"""Decode PSX VAB voices, retaining the VAG loop position in sample frames."""
from array import array
import sys
import struct
import wave
from archive import u16, u32

# sound.c gSampleInfo, program number, base MIDI note and maximum volume.
VOICES = {"fly_buzz": (0,60,100), "croak": (3,60,120), "baby": (16,60,120), "hop": (6,58,120),
          "super": (7,60,120), "slurp": (20,60,120), "gulp": (5,60,120),
          "drown1": (1,60,120), "drown2": (2,60,120), "ground": (12,60,120),
          "explode": (17,60,120), "rescue": (9,60,127), "timeout": (10,72,127),
          "tick": (24,72,126), "tock": (25,72,126), "extra_life": (26,72,120),
          "buzz": (21,60,100), "splat": (13,60,120), "splash": (19,60,120),
          "thud": (14,60,120), "splash1": (15,60,120), "dive": (11,60,120),
          "baby_hop": (6,64,126), "complete": (8,72,127), "gold": (22,48,126),
          "gold_croak": (18,60,120), "drumload": (23,60,120)}
ORIGINAL = {"truck": (0,60,110), "dozer": (1,60,110), "purple": (2,60,110),
            "snap": (4,60,110), "munch": (5,60,110), "hiss": (7,60,100),
            "blue": (3,60,110), "lorry": (10,60,110),
            "org_road": (6,68,90), "org_water": (8,60,90)}
SUBURBIA = {"bark": (2,60,120), "bite": (3,60,120), "horn": (1,60,120),
            "mowed": (5,60,120), "truck_horn": (6,60,120), "mower": (8,60,120),
            "swan": (9,60,120), "pelican": (14,60,120),
            "water": (12,60,120), "road": (13,60,120), "wing": (10,60,120)}
FILTERS = ((0,0),(60,0),(115,-52),(98,-55),(122,-60))


def decode(data):
    samples = array("h")
    loop = None
    prev = older = 0
    for offset in range(0,len(data),16):
        block = data[offset:offset+16]
        if len(block)!=16 or block[0]>>4 >= len(FILTERS):
            raise ValueError("Invalid VAG block")
        a,b = FILTERS[block[0]>>4]
        if block[1]&4:
            loop = len(samples)
        for packed in block[2:]:
            for nibble in (packed & 15, packed >> 4):
                signed = nibble-16 if nibble>=8 else nibble
                value = (signed << 12) >> (block[0]&15)
                value += (prev*a + older*b + 32) >> 6
                older,prev = prev,max(-32768,min(32767,value))
                samples.append(prev)
        if block[1]&1:
            if sys.byteorder=="big":
                samples.byteswap()
            return samples.tobytes(), loop if block[1]&2 else None
    raise ValueError("Missing sample end marker")


def export_bank(archive,target,bank,ident,voices):
    body,header = archive.raw(ident),archive.raw(ident+1)
    programs = u16(header,18)
    sizes = 2080+programs*512
    if (header[:4]!=b"pBAV" or u32(header,12)!=len(header)+len(body)
            or sizes+512!=len(header)):
        raise ValueError(f"Unexpected {bank} sound bank")
    folder = target/"sounds"/bank
    folder.mkdir(parents=True,exist_ok=True)
    for name,(program,note,maximum) in voices.items():
        tone = 2080+program*512
        index = u16(header,tone+22)
        if program>=programs or not 1<=index<=u16(header,22) or u16(header,tone+20)!=program:
            raise ValueError(f"Missing sound program {program}")
        start = sum(u16(header,sizes+i*2)*8 for i in range(index))
        end = start+8*u16(header,sizes+2*index)
        if end>len(body):
            raise ValueError("Truncated sound bank")
        center = header[tone+4]+header[tone+5]/128
        rate = round(44100*2**((note-center)/12))
        samples,loop = decode(body[start:end])
        with wave.open(str(folder/(name+".wav")),"wb") as output:
            output.setparams((1,2,rate,0,"NONE","not compressed"))
            output.writeframes(samples)
        volume = maximum*header[24]*header[32+16*program+1]*header[tone+2]/127**4
        yield name,(f'{bank}/{name}.wav',volume,loop,maximum,(len(samples)*15+rate-1)//rate)


def export_sounds(archive,target):
    sounds = dict(export_bank(archive,target,"gen",552,VOICES))
    sounds.update(export_bank(archive,target,"sub",568,SUBURBIA))
    sounds.update(export_bank(archive,target,"org",562,ORIGINAL))
    sounds.update(export_bank(archive,target,"swp",564,{
        "barrel_pop":(1,60,120),"geiger":(2,60,120),"hollow":(3,60,120),
        "rat":(4,60,120),"flume":(5,60,120),"weir":(8,60,100),
        "recycle":(10,60,100),"slipping":(11,60,120),
        "crusher":(16,60,120),"snail":(17,58,127)}))
    return sounds


def voice_group(path):
    # sound.c gSampleInfo selects gGroupInfo per cue, even within a bank.
    # XA tracks play independently of the SPU's 24 effect voices.
    if path.startswith("music/"):
        return 503
    if path.startswith("gen/"):
        entity = {"fly_buzz", "buzz", "dive", "splat", "thud", "splash1", "baby", "splash"}
        return 502 if path[4:-4] in entity else 501
    player = {"org/munch.wav", "swp/barrel_pop.wav", "swp/hollow.wav", "sub/bite.wav", "sub/mowed.wav"}
    return 501 if path in player else 502


def sound_node(sounds,ident,parent,label,name,pitch=0,radii=None,*,enabled=True):
    path,volume,loop,maximum,ticks = sounds[name]
    fields = [f'object {ident} {parent} Sound {label}',f'File = "{path}"',f'Enabled = {str(enabled).lower()}',
              f'Looped = {str(loop is not None).lower()}',f'LoopStart = {loop or 0}',
              f'Volume = {volume:.9g}',f'Pitch = {pitch}',
              'PitchMod = 60', f'SoundGroup = @{voice_group(path)}']
    if radii:
        fields.extend([f'MinRadius = {radii[0]}',f'MaxRadius = {radii[1]}',f'VolumeSteps = {maximum}'])
        if loop is None:
            fields.append(f'RepeatTicks = {ticks}')
    return "\n".join(fields)


def ambience(data,sounds,road_book=53,prefix="",water_only=False):
    # Form_library_sub static noise. The two script registers follow MR_MAT.
    entries = u32(data,88)
    count = {"water":0,"road":0}
    for i in range(u16(data,entries+8)):
        offset = u32(data,entries+12+4*i)
        uid,book = struct.unpack_from("<HH",data,offset+2)
        if book!=road_book+1 and (water_only or book!=road_book):
            continue
        name = "road" if book==road_book else "water"
        count[name] += 1
        x,y,z,near,far = struct.unpack_from("<iiiII",data,offset+44)
        label = f"{name.capitalize()}{count[name]}"
        yield sound_node(sounds,20000+uid,210,label,prefix+name,radii=(near,far))
        yield f"Position = {x} {y} {z}\nSourceId = {uid}"
