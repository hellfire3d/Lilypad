"""Build 71 DEMO_DATA resources and controller bits from FROG.H."""
from struct import unpack_from
from transforms import vector

# The disc orders Sky before Suburbia and Swamp. JUN2 has no recording.
RECORDINGS = {name:index for index,name in enumerate("""
CAV1 CAV3 CAV4 DES1 DES2 DES3 DES4 DES5 FOR1 FOR2 JUN1
ORG1 ORG2 ORG3 ORG4 ORG5 SKY1 SKY2 SKY3 SKY4 SUB1 SUB2 SUB3 SUB4 SUB5
SWP1 SWP2 SWP3 SWP4 SWP5 VOL1 VOL2 VOL3
""".split(),13)}
COMMANDS = {0:"U",1:"R",2:"D",3:"L",0x80:".",0x88:"S",0x90:"T",0xa0:"<",0xc0:">"}


def recording(archive,code):
    # tempopt.c explicitly removed Jungle and Caves 3 from the retail reel.
    if code in ("JUN1","CAV3") or code not in RECORDINGS:
        return None,""
    raw=archive.raw(RECORDINGS[code])
    ticks,x,z=unpack_from("<3I",raw)
    if not 0<ticks<=len(raw)-12:
        raise ValueError(f"Truncated {code} demo")
    # At most one input can be read in a logic tick. The remaining bytes
    # in the fixed 1800-byte array are outside the playback interval.
    commands="".join(COMMANDS[b] for b in raw[12:12+ticks])
    return (x,z),commands


def demo(commands,spawn,facing,examples):
    if not commands:
        return ""
    ticks=len(commands)
    lines="\n".join(commands[i:i+64] for i in range(0,len(commands),64))
    source=(examples/"Demo.lua").read_text("utf8").strip().replace("$INPUTS",lines)
    position=vector(spawn)
    return (f"object 341 1 Script Demo\nEnabled = false\nRunAsDemo = true\nDuration = {ticks}\n"
            f"Controller = @21\nSpawn = @342\nsource <<LUA\n{source}\nLUA\n"
            f"object 342 341 SpawnLocation DemoSpawn\nFollowGround = true\nPosition = {position}\nYaw = {facing*90}")
