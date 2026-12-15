"""Form reactions and editable controllers for moving and checkpoint hazards."""
from script_values import controller, Reference, WorldOffset
from sounds import sound_node


def dog(uid, sounds, wait):
    yield 'UseMapGroups = true\nAnimation = "Action0"\nDeathAnimation = "Bitten"'
    fields = dict(WaitTicks=wait, FallChance=500, FallTicks=50, BiteTicks=50,
                  MouthOffset=(0,0,192), BarkDistance=1024,
                  Actions=dict(RunAction="Action0", FallAction="Action1", BiteAction="Action2"))
    yield from controller(uid, "Patrol", fields)
    yield sound_node(sounds, 50000+uid, 30000+uid, "Bark", "bark")
    yield sound_node(sounds, 60000+uid, 30000+uid, "Bite", "bite")


def crocodile(uid, sounds, voice):
    yield 'UseMapGroups = true\nDeathAnimation = "Flop"'
    fields = dict(SwimTicks=30, SnapTicks=30, SwimAction="Swim", SnapAction="Snap")
    yield from controller(uid, "Crocodile", fields)
    yield sound_node(sounds, 50000+uid, 30000+uid, "Snap", voice, radii=(768,1536))


def guard(uid, sounds):
    # FORM_DEATH_FLOP on contact, followed by the head's own hit callback.
    yield 'DeathAnimation = "Flop"'
    fields = dict(Goals=Reference(31), Offset=WorldOffset("Goals", (0,-100,50)),
                  Advance=WorldOffset("Offset", (0,0,-100)),
                  WarningScale=0.75, WaitTicks=60, WarningTicks=60, GuardTicks=120,
                  ResetTicks=60, SnapTicks=20, SnapAction="Snap")
    yield from controller(uid, "Guard", fields, template="CrocHead")
    yield sound_node(sounds, 50000+uid, 30000+uid, "Snap", "snap", radii=(512,1536))
    yield sound_node(sounds, 60000+uid, 30000+uid, "Munch", "munch")


def bonus_fly(uid, sounds):
    fields = dict(Goals=Reference(31), Offset=WorldOffset("Goals", (0,-256,-50)),
                  WaitTicks=60, VisibleTicks=120, Points=250)
    yield from controller(uid, "VisitCheckpoint", fields, template="BonusFly", owner=10000)
    yield sound_node(sounds, 50000+uid, 30000+uid, "Gulp", "gulp")
