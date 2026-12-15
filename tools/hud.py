"""Editable controls and artwork from the single-player HUD scripts."""
from models import wad
from textures import Library

TIMER_DIGITS = [108,100,101,102,103,104,105,106,107,99]


def hud(archive, target, common):
    generic = Library(archive, target, 100, "gen", wad(archive, 99)[100])
    lives = common.sequence("lives", [704,696,697,698,699], 2)
    big = common.sequence("lives_big", [700,701,702,703,695], 2)
    for i in range(3):
        yield (f'object {51+i} 40 ImageLabel Life{i+1}\nPosition = 1 {-16-i*24} 1 -26\nAnchorPoint = 1 1\n'
               f'Size = 0 24 0 16\nImage = "{lives}"\nBlendMode = "Normal"\nVisible = {"true" if i<2 else "false"}')
    for i in range(2):
        yield (f'object {54+i} 40 ImageLabel TripleLife{i+1}\nPosition = 1 {-16-i*30} 1 -40\nAnchorPoint = 1 1\n'
               f'Size = 0 30 0 20\nImage = "{big}"\nBlendMode = "Normal"\nVisible = false')
    for i in range(5):
        frames = [196 if j == 162 else 162 if j == 196 else j for j in range(162+i*7,169+i*7)]
        track = generic.sequence(f"baby{i+1}", frames, 2)
        yield f'object {60+i} 40 ImageLabel Goal{i+1}\nPosition = 0 {16+i*16} 1 -44\nSize = 0 16 0 16\nImage = "{track}"\nBlendMode = "Normal"\nVisible = false'


def help_labels(common):
    # HUD.C Hud_item_help_messages, GAMEFONT.C std_font.
    messages = [("SuperHop","SUPERHOP"), ("Tongue","TONGUE"), ("Croak","CROAK"),
                ("SuperTongue","SUPER TONGUE"), ("AutoHop","AUTO-HOP"), ("QuickJump","QUICK JUMP"),
                ("SuperLight","BRIGHTEN"), ("LoseTime","LOSE TIME")]
    for i,(name,message) in enumerate(messages,183):
        yield (f'object {i} 181 TextLabel {name}\nText = "{message}"\n'
               f'Image = "{common.image(480)}"\nTextXAlignment = "Center"\n'
               'Position = 0 0 0 0\nSize = 0 160 0 24\nColor = 255 255 255\n'
               'BlendMode = "Add"\nVisible = false')


def start_panel(common,seconds):
    # HUD.C HUD_script_start_level and Hud_checkpoint_anim_gather, NTSC.
    yield ('object 231 40 Frame LevelStart\nPosition = 0 0 0 0\nSize = 1 0 1 0\n'
           'Opacity = 0\nVisible = false')
    yield 'object 232 231 Frame Frogs\nPosition = 0 0 0 0\nSize = 1 0 1 0\nOpacity = 0\nVisible = false'
    for i in range(5):
        yield (f'object {233+i} 232 ImageLabel Baby{i+1}\nPosition = 0.5 {-80+40*i} 0.5 40\n'
               f'GatherTarget = 0 {16+16*i} 1 -44\nInitialDelay = {5+5*i}\nSize = 0 16 0 16\n'
               f'Image = "gen/baby{i+1}.anim"\nImageTick = 0\nBlendMode = "Normal"')
    yield 'object 238 231 Frame Clock\nPosition = 0.5 0 0.5 50\nAnchorPoint = 0.5 0\nSize = 0 64 0 32\nOpacity = 0'
    tens,units = divmod(min(seconds,99),10)
    clock = [("Tens",TIMER_DIGITS[tens],0,0),("Units",TIMER_DIGITS[units],32,0),("Seconds",1801,64,16)]
    for i,(name,image,x,y) in enumerate(clock):
        w,h = common.headers[image][-2:]
        yield (f'object {239+i} 238 ImageLabel {name}\nPosition = 0 {x} 0 {y}\n'
               f'Size = 0 {w} 0 {h}\nImage = "{common.image(image)}"\nBlendMode = "Normal"')
    yield 'object 242 231 Frame Prompts\nPosition = 0.5 5 0.5 36\nSize = 0 0 0 0\nOpacity = 0'
    prompts = [("HopToIt",1101),("GoFrogger",1099),("Go",1098),
               ("GoGetEm",1100),("JumpToIt",1096),("Croak",1097)]
    for i,(name,image) in enumerate(prompts,243):
        w,h = common.headers[image][-2:]
        yield (f'object {i} 242 ImageLabel {name}\nPosition = 0 {-(w//2)} 0 0\n'
               f'Visible = {str(i==243).lower()}\nEnabled = true\n'
               f'Size = 0 {w} 0 {h}\nImage = "{common.image(image)}"\nBlendMode = "Normal"')


def bonus_panel(common):
    # HUD_script_trigger_collected, relative to the 200 x 60 background.
    yield ('object 161 40 Frame Rescue\nPosition = 0.5 0 0.5 0\nAnchorPoint = 0.5 0.5\nSize = 0 200 0 60\n'
           'Color = 96 96 96\nBlendMode = "Subtract"\nVisible = false')
    yield 'object 162 161 Frame Details\nPosition = 0 0 0 0\nSize = 1 0 1 0\nOpacity = 0'
    labels = [("Seconds",1801,132,11), ("Bonus",1158,40-common.headers[1158][-2]//2,38)]
    labels.extend((f"Time{i+1}",1665,100+i*16,11) for i in range(2))
    labels.extend((f"Points{i+1}",1665,100+i*16,36) for i in range(5))
    for index,(name,image,x,y) in enumerate(labels,163):
        w,h = common.headers[image][-2:]
        yield (f'object {index} 162 ImageLabel {name}\nPosition = 0 {x} 0 {y}\n'
               f'Size = 0 {w} 0 {h}\nImage = "{common.image(image)}"\nBlendMode = "Add"')
    yield ('object 172 161 ImageLabel Baby\nPosition = 0 30 0 5\nSize = 0 16 0 16\n'
           'Image = "gen/baby1.anim"\nBlendMode = "Normal"')


def results_panel(common,next_title):
    # tempopt.c LevelCompleteStartup, NTSC single player.
    yield ('object 263 261 Frame Shade\nPosition = 0 0 0 0\nSize = 1 0 1 0\n'
           'Color = 96 96 96\nBlendMode = "Subtract"')
    def art(index):
        return common.image(index), *common.headers[index][-2:]
    labels = []
    def number(prefix,count,x,y):
        labels.extend((f"{prefix}{i+1}",art(1665),x+16*i,y) for i in range(count))
    for slot in range(1,6):
        y = 50+20*(slot-1)
        labels.append((f"Baby{slot}",(f"gen/baby{slot}.anim",16,16),79,y))
        number(f"Time{slot}_",2,100,y)
        labels.append((f"Seconds{slot}",art(1801),132,y))
    labels.extend([("TotalTime",art(1105),168,60),("Seconds",art(1801),242,80),
                   ("TotalScore",art(1104),162,105)])
    number("Total",3,194,80)
    number("Score",6,174,125)
    footer = ([("Next",art(1112),150),("Title",next_title,170),("Confirm",art(1670),190)]
              if next_title else [("ZoneComplete",art(1106),190),("Confirm",art(1670),208)])
    for name,image,y in footer:
        labels.append((name,image,184-image[1]//2,y))
    for index,(name,(path,w,h),x,y) in enumerate(labels,264):
        yield (f'object {index} 261 ImageLabel {name}\nPosition = 0.5 {x-184} 0.5 {y-120}\n'
               f'Size = 0 {w} 0 {h}\nImage = "{path}"\nBlendMode = "Normal"')


def score_images(common):
    # Score_library and bmp_pointers. Five-point hops have no image.
    images = {10:109, 25:362, 50:114, 75:116, 100:110, 150:111, 200:112,
              250:113, 500:115, 1000:361, 5000:360}
    labels = [(f"Points{points}", image) for points, image in images.items()]
    labels.append(("ExtraLife", 1384))
    labels.extend([("SmallTime",1530),("MediumTime",1528),("LargeTime",1529),("Penalty",1531)])
    for index, (label, image) in enumerate(labels,193):
        w, h = common.headers[image][-2:]
        yield (f'object {index} 77 ImageLabel {label}\nImage = "{common.image(image)}"\n'
               f'Position = 0 0 0 0\nAnchorPoint = 0.5 0.5\nSize = 0 {w} 0 {h}\nBlendMode = "Normal"\nOpacity = 0.5')
