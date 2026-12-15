"""PSX XA stereo music. Read only complete Mode 2 Form 2 sectors."""
from array import array
from pathlib import Path
import sys
import wave

# XALIST.H and PLAYXA.C. File, channel and DEF_XA_LENGTH(mm,ss,ff).
TRACKS = {"suburbia1": ("L_TUNES1.STR",6,2,4,22),
          "sewer1": ("L_TUNES1.STR",4,2,5,1),
          "caves1": ("L_TUNES1.STR",2,2,5,21),
          "caves2": ("L_TUNES1.STR",5,2,4,24),
          "caves_complete": ("L_TUNES4.STR",0,0,9,21),
          "swamp_complete": ("L_TUNES4.STR",6,0,9,21),
          "suburbia2": ("L_TUNES1.STR",3,2,5,7),
          "original1": ("L_TUNES2.STR",0,2,4,1),
          "jungle1": ("L_TUNES2.STR",3,1,59,22),
          "jungle_complete": ("L_TUNES4.STR",3,0,9,21),
          "original2": ("L_TUNES3.STR",3,1,23,29),
          "retro_complete": ("L_TUNES4.STR",4,0,9,21),
          "suburbia_complete": ("L_TUNES5.STR",1,0,9,21),
          "game_over": ("L_TUNES5.STR",3,0,7,0)}
TRACKS.update({
    "sky1": ("L_TUNES1.STR",0,2,25,21),
    "industrial2": ("L_TUNES1.STR",1,2,8,4),
    "jungle3": ("L_TUNES2.STR",1,2,1,0),
    "desert1": ("L_TUNES2.STR",2,2,0,4),
    "sewer2": ("L_TUNES2.STR",4,1,58,25),
    "industrial1": ("L_TUNES2.STR",5,1,58,11),
    "desert2": ("L_TUNES2.STR",6,1,50,1),
    "forest1": ("L_TUNES3.STR",1,1,23,23),
    "sky2": ("L_TUNES3.STR",2,1,24,10),
    "desert_complete": ("L_TUNES4.STR",1,0,9,21),
    "forest_complete": ("L_TUNES4.STR",2,0,9,21),
    "sky_complete": ("L_TUNES5.STR",0,0,9,21),
    "volcano_complete": ("L_TUNES5.STR",2,0,9,21),
})
FILTERS = ((0,0),(60,0),(115,-52),(98,-55))
SYNC = bytes.fromhex("00 ff ff ff ff ff ff ff ff ff ff 00")


def decode_sector(data, history):
    pcm = array("h", [0]) * (18*8*28)
    for group in range(18):
        base = 8+group*128
        # Each four-byte parameter group occurs twice. Bytes 4..11
        # cover the eight sound units, low nibble left and high right.
        if (data[base:base+4]!=data[base+4:base+8] or
                data[base+8:base+12]!=data[base+12:base+16]):
            raise ValueError("Damaged XA sound parameters")
        for unit in range(8):
            header = data[base+4+unit]
            if header>=64 or header&15>12:
                raise ValueError("Unsupported XA sound parameter")
            a,b = FILTERS[header>>4]
            scale = 1 << (12-(header&15))
            side = unit&1
            prev,older = history[side]
            out = group*224+(unit//2)*56+side
            start = base+16+unit//2
            for byte in data[start:start+112:4]:
                n = byte>>4 if side else byte&15
                value = ((n^8)-8)*scale + ((prev*a)>>6) + ((older*b)>>6)
                older,prev = prev,max(-32768,min(32767,value))
                pcm[out] = prev
                out += 2
            history[side] = prev,older
    if sys.byteorder=="big":
        pcm.byteswap()
    return pcm.tobytes()


def export_music(stream, target, track="suburbia1"):
    filename,channel,minutes,seconds,frames = TRACKS[track]
    sectors = ((minutes*60+seconds)*150+frames*6+7)//8
    path = Path(stream)
    output = target/"sounds"/"music"/(track+".wav")
    output.parent.mkdir(parents=True,exist_ok=True)
    history = [(0,0),(0,0)]
    with path.open("rb") as source, wave.open(str(output),"wb") as wav:
        prefix = 16 if source.read(12)==SYNC else 0
        size = 2336+prefix
        wav.setparams((2,2,37800,0,"NONE","not compressed"))
        for i in range(sectors):
            source.seek((i*8+channel)*size+prefix)
            sector = source.read(2336)
            if (len(sector)!=2336 or sector[:4]!=sector[4:8] or
                    sector[1]!=channel or sector[2]&0x24!=0x24 or sector[3]!=1):
                raise ValueError(f"Expected complete 2336 or 2352-byte XA sectors from {filename}")
            wav.writeframesraw(decode_sector(sector,history))
    return "music/"+output.name
