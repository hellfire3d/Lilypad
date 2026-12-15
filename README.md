# Lilypad

ribbit

Lilypad Studio is a Windows level editor with a standalone PC player. Both use the
same scene reader, Lua 5.1.5 runtime and OpenGL renderer. The
player uses SDL2. Only Studio needs Qt and the OpenRBX widgets.

## Getting started

[Build on Windows](#build-on-windows) and choose **File → New** to try
the editor with the included example. The repository contains the source,
Lua scripts and import templates. It excludes Frogger disc files and
extracted game content.

To play the original levels, use **File → Install Frogger Content…** with
your own files on each machine. Choose a new output folder such as
`build/Frogger`. Keep a separate backup of edited levels and custom assets
before moving computers. A fresh import recreates the stock content only.

## Rendering settings

Choose **Tools → Settings… → Rendering → General** to preview a look.
**Close** saves the preferences for Studio and the standalone player. Escape
cancels. **Reset All Settings** restores fixed-function rendering without
changing any level or exported assets.

| Setting | Choices |
| --- | --- |
| Ambient Occlusion | Off, Low, Medium or High. Strength changes within a fixed 96-unit neighborhood. |
| Directional Shadows | Off, Sharp or Soft. Opaque level geometry and moving meshes cast shadows along Lighting → LightDirection. Water can receive shadows. |
| Faceted Lighting | Off, Natural or Warm. Light individual triangles with neutral tones or warm highlights and cool shade. |
| Texture Detail | Original, Reduced or Flat. Reduced blends toward a simplified palette. Flat uses up to four representative colors per image. Both preserve the original alpha and transparency masks. |
| Model Interpolation | On blends all flipbook and rigid animations. Off keeps discrete poses. Per Mesh (default) follows each MeshEntity's InterpolateAnimation value, including changes made by Lua. |

The optional effects use GLSL 1.20. Shadows use a camera-centered depth map.
Ambient occlusion uses a floating-point framebuffer and only considers visible
opaque surfaces. The HUD and selection overlays stay outside these effects.

## Open a level

Start `build/pc/bin/LilypadStudio.exe`. Use **File → Open** to select a
Lilypad `.ffs` file, or **File → New** for an asset-free example. The example
has a camera orbit script. **Run** starts scripts using the current edits.
**Reset** discards simulation changes. Only open trusted scenes. Lua has a
limited environment and an instruction hook, but this is not a security sandbox.

**File → Install Frogger Content…** takes an original PlayStation `.mwd` and
its matching US Build 71 PS-X executable (`SLUS_005.06` or a renamed `.exe`).
The importer checks the executable CRC32 and reads the resource tables without
executing the file. It stages the conversion in a temporary folder and refuses
to replace existing content. The Windows Python launcher and Python 3.9+ are
required for the import. The editor opens Lily Islands (`maps/SUB1.ffs`) after a successful
install. The installer exports all 34 single-player maps, including the Jungle revisit.
Multiplayer arenas are excluded.

Use **File → Open Frogger Level…** to browse the active content folder.
Type a title or map code and press Enter, or double-click a row. Each file
contains the editable level and its player and game scripts.

New imports extract the original level pictures and title bitmaps to
`vram/select/` and link them in `project.json`. JUN2 has no matching
entry in the original select menu. Older folders still open by filename.

Select the optional music streams in the installer or pass their paths on
the command line. The development `--source` import finds them under
`merge/`. Missing streams leave their music cues silent.

| Music | Disc stream | Installer argument |
| --- | --- | --- |
| Caves, Suburbia, SKY2, VOL1, VOL3, SWP3 and SWP5 | L_TUNES1.STR | `--music` |
| Desert, Jungle, FOR1, ORG1–2, SWP1–2, SWP4 and VOL2 | L_TUNES2.STR | `--retro-music` |
| FOR2, ORG3–5, SKY1, SKY3 and SKY4 | L_TUNES3.STR | `--retro-second` |
| Caves, Desert, Forest, Jungle, Retro and Swamp endings | L_TUNES4.STR | `--zone-music` |
| Sky, Suburbia and Volcano endings plus Game Over | L_TUNES5.STR | `--sub-zone-music` |

The content folder holds `project.json`, `maps/`, `models/`, `sounds/`, `vram/`
and an `original/` copy of the MWD and index. Each map uses its original code
as the filename. For example, `maps/SWP5.ffs` opens Reservoir Frogs.
PNG files are decoded from the supplied VLOs. Each line of an
`.anim` contains a relative PNG filename, a comma and a positive duration in
30 Hz ticks. No game data is bundled with the source.

Imported PNGs keep palette word zero transparent and 0x8000 solid black.
Where a VLO shortens a UV axis by one texel, the PNG carries that setting
in an optional `lpUV` chunk (bit 0 for X, bit 1 for Y). New images and
images saved without that metadata use the full width and height.
Face **Blend** controls how visible pixels combine with the background.
**QuarterAdd** adds one quarter of the face color to the background.
Some PSX palettes mix solid and blendable colors. Imported PNGs with both
carry an optional `lpST` chunk. It stores one bit per pixel in row order,
least significant bit first, without row padding. On a blended face,
set bits use the selected blend mode and clear bits stay solid. Alpha
zero still cuts a hole. Opaque faces ignore the mask. New PNGs without a
mask apply the selected mode to the whole visible image. An external
image editor may discard these private chunks when saving changes.

## Play a level

Open a playable scene and press F5. After the opening camera sweep, tap an
arrow or WASD to hop one square. Hold a direction pressed during a hop
through landing to queue the next one. Space super-jumps in the facing
direction. Press X to catch a fly, including during a hop. Press C to croak.
Q and E turn the camera a quarter-turn. In Lily Islands, time the first forward
hop for a passing log. Ride the bird from the high bank to reach the purple
checkpoint. Enter confirms the results screen. F6 pauses and Shift+F5
resets Studio playback.

Choose **Tools → Run Demo** or launch `LilypadStudio.exe --demo "path/to/level.ffs"`
to replay an original recording in a temporary copy of the level. Recordings
are available in 31 of the 34 levels. The released game excluded the skiing
and first Jungle recordings. The Jungle revisit has none. Normal play leaves **Workspace → Demo** disabled.

Edit **DemoSpawn**, **Duration** (simulation ticks) or the command string in
**Demo** to change the replay. Each stationary input poll consumes one character,
including polls during grid slides. Jumps and camera waits hold the cursor.
Use `U R D L` for directions, `S` for super jump, `T` for tongue, `< >` for camera
turns and `.` for idle. When the timer ends, Studio returns control to you.
The session stays in demo mode so it cannot award campaign progress.

After the last life, **Workspace → GameOver** runs the original 165-tick
countdown. The scene stays visible for 30 ticks, then fades over 30 ticks.
Press Enter or click the title from tick 76 to skip the rest. The fade and
title are separate controls in **StarterGui → GameOver**. The script's
**Track** uses channel 3 of L_TUNES5.STR when supplied. Set **NextLevel**
to a sibling .ffs to receive `game.Arrival.Score` in standalone play.
Until the high-score page is available, the default is to restart the
level when the countdown or skip finishes.

The imported level contains the following editable Workspace scripts.

* `GameRules` handles scoring, the clock, lives, checkpoints and retries.
* Under Frog, `Sight` checks terrain between the frog and a fly. `Tongue`
  controls reach, timing and retrieval. Each fly has its own `Hover` script.
* `PlayerController` reads input and advances `Players.Player1.Character`.
  Turn off `IntroEnabled` for the shorter start used on respawn.
  **StartTicks** and **RespawnTicks** set the camera countdowns.
* `LevelStart` waits for the first bounce, gathers the five animated
  babies and fills the time bar. The game clock starts when the HUD
  sequence ends. Movement also waits for the camera to settle.
* `FrogMovement` handles the 16.16 jump, freefall, landing and platform
  calculations from FROG.C and COLLIDE.C. Its child `PlatformMotion` handles
  centering and facing on moving objects. Platform meshes expose
  **NoCenterX** and **NoCenterZ** independently. Each skips centering along
  its local axis between the end tile centers. Beyond those centers the
  frog still slides inward. **CenterSpeed** and **StruggleDistance** on
  `PlatformMotion` set the slide speed and animation threshold in map units.
  `CliffRoll` uses the linked
  surface normal to find a lower square and rolls for 20 ticks per tile.
  North and east bounce walls also block entry from the opposite side.
* Two Pad objects have a `Spin` script. **Spin → AngularStep → Value** is measured in
  4096 units per turn. The original step of 32 wraps after 128 updates
  and the script loops on the following tick. **NoRotationSnapping**
  preserves the incoming heading. **NoEntityAngle** keeps takeoff
  aligned with the camera's world directions.
* Static lily pads, lilies and reeds use **Behavior → UseMapGroups**.
  **LiveEntities** links them at level load and restarts their material
  animation on entry. A child script using `TrackMesh` controls its own
  group membership. Spinning pads stay active even outside the view.
* **Transform → BasisX**, **BasisY** and **BasisZ** preserve the original
  matrix columns where needed. One unit is 4096. Pitch, yaw and roll
  are relative to that orientation. Clearing an aligned mesh's Path
  saves its current orientation, including bank, as the new basis.
* `CameraController` runs the opening sweep, follows the player and switches
  between zone cameras using the timing and offset math from CAMERA.C.
* `UpdateHUD` targets `StarterGui.HUD`. Its controls follow the viewport
  using parent-relative **Position**, **Size** and **AnchorPoint**.
  Text controls read the imported bitmap font. Buttons expose
  `Activated:connect(...)` and an optional keyboard shortcut through `Key`.

Use **Insert → MeshEntity** to select an FMD file. Select a mesh and insert
a Script to control it through `script.Parent`. For example, a turtle can
call `script.Parent:Play("Swim")`. **Insert → GUI** adds screens, frames,
labels and buttons. Use Explorer and Properties to place and edit controls.
The Lua templates in `examples` are embedded in newly imported levels.
Edits in Studio belong to the individual level.

### Object Browser

Open **View → Object Browser** or right-click an object in Explorer.
The left pane lists classes and a separate entry for the selected instance.
The right pane lists methods, properties and events. Select a member to see
its declaration. Double-click a recognized level declaration to jump to its line in the script.
The class list includes properties found across the level, so optional properties
can differ between instances. Select an instance for its own fields and children.
Double-click a child, **Parent** or a saved object reference to select it in
Explorer and inspect its members. A value object's entry shows its saved setting.
On a MeshEntity, select **GetAnimations()** to see the saved model's clip names
and durations or **GetPartNames()** to see its named parts.

The editor recognizes top-level Lua declarations on `game`, `script` and
`player` bound to `game.Players.Player1`. It does not execute the level to build
the list. During play, reopen the browser or select an object to inspect its
current Lua members. Double-click a table such as **Player1 → Motion** to
inspect its named fields and functions. The browser follows one table level
and reads Lua parameter names and source locations without calling the function.
The script editor selects the definition and leaves the original Explorer
selection in place. Return to the browser tab to continue at the same member.

### Value objects

Select a parent and choose **Insert → Value** or right-click it in Explorer.
Rename the child, then edit **Data → Value**. Choose **IntValue** for signed
32-bit integers, **NumberValue** for fractional numbers, **StringValue** for
text, **FileNameValue** for a file path, **BoolValue** for a switch, **Vector3Value** for a vector, or **ObjectValue**
for a reference. Pick **(None)** to clear an ObjectValue.

For example, insert an IntValue named `Counter` beneath a Script.

```lua
local counter = script.Counter
local connection = counter.Changed:connect(function(value)
    print(value)
end)
counter.Value = counter.Value + 1
connection:disconnect()
```

The event receives the new value only when the value changes. Assign a whole
vector to update a Vector3Value. Changes during play stay in the simulation.

### Configure a script

Insert an IntValue named `PauseTicks` under the script and an ObjectValue
named `Platform` pointing to a moving mesh. Edit each child's Value in
Properties. Use FileNameValue for filenames. Delete a setting by deleting
its child in Explorer after removing any references in the script.

```lua
local platform = script.Platform.Value
platform.RunnerActive = false
wait(script.PauseTicks.Value)
platform.RunnerActive = true
```

Lua tabs show line numbers by default. Click a number to select the line.
**Edit → Script → Display Line Numbers** toggles the margin. **Ctrl+F**
opens Find for the current script and uses any single-line selection as
the query. Choose whole-word or case-sensitive matching and a direction.
**F3** repeats the search, **Shift+F3** reverses it and **Esc** closes
the dialog. Searches wrap. In the level view F3 opens the collision grid.

**Tools → Check Script Syntax** (Ctrl+Shift+K) compiles all scripts with
Lua 5.1 without executing them. Studio opens the first error and selects
the reported line. F5 checks enabled scripts before starting a new run.
During play, a Lua failure stops the run and opens the script at the
failing line. This also works for callbacks and scripts resumed by wait(),
even when multiple scripts have the same name.

## Pickups and help

Insert a **SpriteBillboard** or **MeshEntity** anywhere under Workspace.
Choose the artwork or model, set **Tongueable** and enter the **Kind** in
Properties. The tongue checks range and line of sight when choosing a target.
Existing flies have a Hover script that controls phase and speed.

Under **Frog → Tongue**, edit **SwallowScale**, **GrowTicks** and
**ShrinkTicks** to change the effect after a catch. The default grows the
player to 1.25 times its size over four ticks and shrinks it over four more.
Set **SwallowScale** to 1 to keep the player at its normal size. A carried
baby follows the changing scale and position throughout the effect.

In Lily Islands, select **Workspace → Entities → Butterfly**. Its imported
reward is `fly_100`. Edit **Path** and **Speed** to change its flight.
The butterfly's path keeps advancing during the grab. As the tongue
retracts, each tick starts from the butterfly's new path position. The
last frame places it at the mouth. It stays collected even if the camera
leaves its group and returns. Restarting the level restores it.
On spinning pads, expand **Spin → Splash**
to edit the sound triggered one tick after landing.

| Kind | Effect in the Lily Islands template |
| --- | --- |
| `fly_10`, `fly_25`, `fly_50`, `fly_100`, `fly_200`, `fly_500`, `fly_1000`, `fly_5000` | Award the indicated score |
| `extra_life`, `black_fly` | Add a life or deduct up to 500 points |
| `auto_hop`, `quick_jump`, `super_tongue` | Repeat held directions, shorten ordinary hops or extend tongue range |
| `fly_min`, `fly_med`, `fly_max` | Add 2, 5 or 10 seconds up to 75 seconds. These flies return after a rescue or death. |
| `black_time` | Accelerate the countdown and then return to normal speed |
| `glow_worm`, `fat_fire_fly` | Increase the light radius. Enable **Lighting → Darkness** to see the effect. |

**Frog → PowerUps** sets durations in ticks. Use
`game.Players.Player1:GivePowerUp("quick_jump")` to grant a movement
or tongue power from another script. Its timer stays active at zero for
one last control update. **FrogMovement → Jump → Timing → QuickHopTicks** sets how
long each quick jump takes. **Frog → TimeFlies** sets time rewards and
the countdown ramp. **Workspace → CaveLight** controls the two light
rewards. Darkness decay defaults to zero in Lily Islands.

Edit the prompts under **StarterGui → HUD → Help**. **TextXAlignment**
offers Left, Center and Right. **Workspace → DisplayHelp** controls the
16-tick fades and 24-tick hold. A first-use prompt appears once per game.
Power-up messages can interrupt it and repeat on each collection.

## Croaking and sounds

Select **Workspace → Frog → Croak** to change the key, timing and
echo range. The throat inflates over six ticks, holds for four and
deflates over six. The same script temporarily expands both squared
lighting radii. Enable **Lighting → Darkness** to see the change.
**EchoRange** is in world units. The nearest uncollected checkpoint
strictly inside 4096 units (16 tiles) replies. The spawn is outside
that range in Lily Islands.

Open a checkpoint's **Checkpoint** script to change its idle, reply and
jump clips. Its reply sound starts at the end of the player's croak.
The reply animation waits for frame zero. At close range the checkpoint
also checks for a jump each time its idle animation reaches frame zero.
**JumpChance** is the denominator of the probability. Zero disables it.

Choose **Insert → Sound** to add a 16-bit mono or stereo WAV from the project's
`sounds` directory. Select a Script first to place the sound underneath
it. For a sound named Call, use `script.Call:Play()`. **Pitch** is in
semitones and **Volume** is a gain multiplier. Optional arguments to
`:Play(offset, left, right)` add a pitch offset and multiply each channel's
gain. The checkpoint script uses the frog's local coordinates for panning.
Pausing also pauses playback. Single-frame stepping is silent.

**Workspace → SoundGroups** contains the imported voice ranges from
`sound.c`. Frogger uses channels 0–4 and Entity uses 5–21. Channels 22–23
remain available. Channel 24 represents the separate music stream. Starting
a new track on it replaces the previous track.

Choose **Insert → SoundGroup**, set **FirstVoice** and **LastVoice** (both
inclusive), then select one or more Sound objects and assign **SoundGroup**
in Properties. Clearing the reference allows any effect channel from 0 to 23.
Setting either endpoint to 24 selects the music stream. Groups that overlap
share channels. A busy group drops new one-shots while waiting loops retry
until stopped or out of range.

Lua can route an existing sound with
`script.Call.SoundGroup = workspace.SoundGroups.Entity`. Changing an active
loop's range restarts it in that range. Moving loops synchronize newest
source first. Leaving hearing range releases the channel and preserves
the source's place. Calling `:Stop()` removes the source.

**PitchMod** controls the pitch variation on a new voice. Imported VAB
effects use the original value 60. **Workspace → Random** implements the
sound table's bit mask in `game:VoicePitch(sound, pitch)`. A nonzero
playback pitch bypasses the draw. Loops keep the same variation when
their volume or pitch bend changes. New Sound objects default to 0.

Use `game.SoundUpdate:connect(function(tick) ... end)` for moving engines.
It runs before the path runners advance, using the previous tick's source
and listener positions. The **Traffic** and **Mowing** scripts use this
event to update their engine loops. On Suburbia cars, expand **Traffic →
PitchBend** to edit the original script's minimum, maximum, speed shift,
range shift and center. The first pass starts the engine. Later passes
bend an existing voice. Moving out of range clears the bend.

**Workspace → VBlankPhase** sets the starting hardware frame counter
for fly motion, buzzing and hop pitch. The NTSC game advances it twice per simulation tick and uses
its low two bits. The standalone default starts at zero. Time spent in the
original menus could change the starting phase. For a sustained sound,
`sound:SetPitchBend(semitones)` changes its pitch without restarting the
loop or drawing another random value. The Hover script uses this for Buzz.

**Workspace → Ambience** holds the five water and three road sources
from Lily Islands. Double-click a sound to focus it. Select its speaker
in the viewport or drag a selection rectangle around several. Move changes
the source position. Resize scales the inner and outer hearing radii
together from the opposite handle. Use **MinRadius** and **MaxRadius**
in Properties to change them separately. The circles are editor guides.

To add a source, select **Ambience** and choose **Insert → Spatial Sound**.
The Ambience script calls `sound:Follow(script.Listener.Value)` each simulation
tick. For a moving source, pass a world position as the second argument
and optionally a pitch offset as the third. Looped sounds follow the
listener without restarting. With Looped off, Follow plays once on entry.
Use `sound:PlayAt(listener, position)` for individual spatial events.
The listener is a MeshEntity. Its local X axis determines stereo panning.
**LoopStart** is the sample frame to return to after the first playthrough.
The importer reads the loop marker from the original VAG blocks.

**Workspace → Music → Track** holds the stereo recording decoded from XA
channel 6 at 37,800 Hz. **Looped** repeats the file until `:Stop()`.
Changing Volume or Pitch on a playing loop keeps its position. The Music
script lowers the volume from 47/127 to 15/127 on rescue or timeout warning
and restores it on respawn. New imports store the multiplier under
**Music → DampedGain → Value**. The original eight-stage volume control starts
at stage 3 and drops to stage 1. Integer conversion gives 47 and 15, so the
multiplier is 15/47.

## Water deaths and timeouts

Under **Workspace → Frog**, **Splash** controls the ripple texture, its
delay, size and fade. The frog moves behind the water layer while the
ripple stays at the entry point. **Water** plays for a water square and
**DeepWater** plays below the map's death height. Deadly ground and pop
squares use separate sounds under **FrogMovement**. **Bubbles** exposes
the original particle capacity, duration, lifetime and scale.

**WaterLighting** applies the underwater colors on the first movement
tick after impact. **Swamp** selects the green water calculation. The
script restores the frog's previous lighting when the player respawns.
On any MeshEntity, **Tint** scales lighting per channel with 128 as
neutral. Turn on **OverrideAmbient** to use the model's **Ambient**
instead of the scene value. For example, the five checkpoint frogs
use 160 on all three channels. These properties are writable from Lua.

Create a **SpriteBillboard** once and change its properties while it lives.
For example, a script under a mesh can show an image for 30 ticks.

```lua
local sprite = Instance.new("SpriteBillboard")
sprite.Image = "fixe/img67.png"
sprite.Position = script.Parent.Position
sprite.Scale = 0.5
sprite.BlendMode = "Add"
sprite.Parent = script
wait(30)
sprite:Destroy()
```

The optional second argument to `Instance.new` sets the parent immediately.
Parent the sprite anywhere under Workspace to display it. Set `Visible` to
false to hide it or set `Parent` to nil to detach it. Runtime instances
last only for the current play session. SpriteBillboard is currently the
only class scripts can construct. ImageTint colors the image and Tint
colors the glow. Set ImageTick to seek and ImageStep to 0 to hold a frame.
DepthOffset optionally shifts particle depth in ordering-table units.
Leave it unset for pickup projection.

**WorldSize** makes the sprite shrink with distance. In Dark Dark Cavern,
the Firefly script starts its own animation when a map group becomes active.
For pickups on paths, **Pickup → PauseOnGrab** freezes the path while the
tongue retracts. Cave fireflies and Suburbia butterflies leave this off.
The second argument to
`game.PickupEaten` is the final tongue position sampled from the spline.
Set a mesh's `DrawBehind` property to draw it before the environment.
Under **Appearance**, turn off **ReceiveShadows** to keep directional shadows
off a mesh. The drifting landscape in Sky uses both settings so that shadows
stay on the playable surfaces.

**GameRules** decrements the clock in `game.PostSimulation`, after
movement and HUD updates. At zero, a hop already in progress can finish.
**TimeoutTicks** controls the timeout sequence. **UpdateHUD** contains
the alternating clock sounds and plays **TimeOut** at 55 ticks remaining.
**MessageTicks** controls how long **StarterGui → HUD → Timeout** appears.

## Edit player animations

Expand **Workspace → Frog → FrogAnimator → Actions**. Select a StringValue
to see the clip picker and its length in ticks. For example, change
**HopAction → Value** to Backflip to keep the same jump physics with a
different animation. The binding is read at the start of each playback.
To change the transition rules, open the script itself. GameRules,
movement and platforms send requests through
`game.Players.Player1.AnimationRequested:fire("Hop")`.

Under **FrogAnimator → Timing**, four IntValues control when clips start.
After **IdleDelay** stationary control ticks, the frog queues a glance
for the next breathing cycle boundary. Set the delay to zero to disable
glances. **PhewInterval** replaces every nth glance with Phew. Lily
Islands uses zero. The importer uses five for Jungle and Volcano, matching
the original scripts. **FallingDelay** and **FreefallDelay** default to
eight and five simulation ticks. A landing during the delay cancels the fall.
The choice of glance uses the shared **Workspace → Random** script.

### Reproducing random events

Set **InitialSeed** to an unsigned 32-bit integer before running the level.
**ContinueStream** carries the state across level transfers. Turn it off to
restart the sequence whenever this level opens. The default seed is
`0x24040001`, the boot value used by [PCSX-ReARMed](https://github.com/libretro/pcsx_rearmed/blob/master/libpcsxcore/psxbios.c).
An original play session can enter a level at a different point in the stream.

**Workspace → Loading → Drum** uses the original loading loop. Its initial
pitch consumes one random draw before play. The script stops it on the first
spawn. Studio loads assets before running scripts, so the loop can start
and stop before the first audio buffer.

Use `workspace.Random:Next()` for the BIOS-style integer from 0 to 32767,
`workspace.Random:OneIn(500)` for the dog's fall check, or
`workspace.Random:Seed(42)` to restart the shared sequence in Lua.
For OneIn, zero disables the event and one forces it. Calling Next in a new
script also advances the sequence for the other entities.

Expand **Frog → Parts** to inspect the 16 rigid parts. **Visible** controls
rendering and viewport picking independently of the contact points used
for collision. For example, `workspace.Frog.Parts.Throat.Visible = true`
reveals the croak sac, which starts hidden in the original game. Each
part's **Scale** is relative to its animated local origin. The
animation clips and original part geometry stay in the FMD.

## Position and size GUI controls

Select a control under **StarterGui**. Expand **Position** or **Size**
in Properties to edit X and Y separately. Each axis has a **Scale** and
an **Offset**. Scale multiplies the corresponding parent dimension, then
Offset adds a distance. Enter all four numbers together in the order
`{xScale, xOffset}, {yScale, yOffset}`. The scene stores four plain numbers.
**AnchorPoint** picks the point on the control that goes at **Position**.
Use `0, 0` for the top left, `0.5, 0.5` for the center or `1, 1` for the bottom right.

This pins the timer to the bottom center while keeping its width in offset units.

```lua
local timer = game.StarterGui.HUD.Timer
timer.AnchorPoint = Vector2.new(0.5, 1)
timer.Position = UDim2.new(0.5, 0, 1, -28)
timer.Size = UDim2.fromOffset(120, 8)
```

Use `UDim2.fromScale(1, 1)` to fill a parent. Combine axes with
`UDim2.new(UDim.new(0.5, -10), UDim.new(0, 24))`. You can add or subtract
dimensions and interpolate with `start:Lerp(goal, alpha)`. The layout follows
[Roblox's position and size model](https://create.roblox.com/docs/ui/position-and-size).

New screens use pixel offsets. Lilypad also supports a **ReferenceSize**
on each **ScreenGui** to scale bitmap artwork and offsets together.
An imported screen uses `460, 300`. Its pixels scale by the smaller of
viewport width divided by 460 and height divided by 300. This makes the
HUD 20% smaller on widescreen displays and fits narrow windows without
stretching the art. Set `0, 0` for physical pixels. Parent fractions always
use the actual available space. Older three-number controls retain their
original 368 × 240 coordinates.

Read `AbsolutePosition` and `AbsoluteSize` for the live rectangle in viewport
pixels, and `PixelScale` for the pixel distance per offset unit. Buttons use
the same rectangle. `workspace.Camera.ViewportSize` gives the drawable size.
`workspace.Camera:WorldToViewportPoint(point)` returns a Vector3 with pixel X
and Y and the camera depth, plus an on-screen boolean. The point is nil
outside the depth range. `game:WorldToScreen(point)` keeps legacy coordinates.

## Edit the HUD and score awards

Set **StarterGui → HUD → LevelStart → Visible** to preview the opening
clock and prompt in Studio. Under **Prompts**, use **Visible** to preview
one image at a time and **Enabled** to include it in the random choice.
Under **Frogs**, each icon has its own **InitialDelay** and **GatherTarget**.
**Workspace → LevelStart** controls the shared timing. For an **ImageLabel**
or **ImageButton**, edit **ImageTick** to seek in an `.anim` and **ImageStep**
to set the rate. Use 0 to hold, 0.5 for half speed or -1 to play backward.
Studio's texture preview uses the same rate. In play, the clock advances
before `game.Tick`, even when hidden. Clones have independent clocks.
Older controls without **ImageStep** follow scene time when **ImageTick**
is absent or negative and hold a nonnegative tick set by a script.

Expand **StarterGui → HUD**. Move **Timer** to move the whole bar and
countdown. **Fill** draws the gradient and **Shade** subtracts brightness
after the fill is drawn. **ScorePanel** uses the same subtractive blend.
GUI controls support Normal, Average, Add, Subtract and QuarterAdd through
**BlendMode**. For imported mixed palettes, only the marked pixels use
the selected effect. **Opacity** applies to both portions of the image.
**Workspace → UpdateHUD** exposes the timer scale in seconds, the warning
threshold and the ten digit images. Large life icons each count for three
spare lives. The active frog is excluded from the display.

Expand **Workspace → GameRules** and edit **Value** on the IntValue
children. **Seconds** sets the countdown on respawn. **StartingLives**
sets the initial count. **MaxLives** caps extra lives. **CheckpointPoints**
sets the rescue award. Set **LifeAwardScore** to zero to disable
score-based extra lives. In a Lily Islands script, call
`game.Players.Player1:AddPoints(50)` to award points and trigger the
player's **ScoreAwarded** signal. The default interval is 10,000 points.

**GameRules → Goals** points to a folder. On start or restart, GameRules
counts the direct MeshEntity children with **Collision** set to **Checkpoint**.
Give each a unique positive integer **Slot**. Scripts, values and sounds can
share this folder. `game.Players.Player1:GetCheckpoints()` returns a copy
of the list sorted by slot. The HUD and croak use that same list. For a
custom level, clear Goals to run without rescues and script the win condition.
The supplied HUD and results artwork cover slots 1 through 5. Additional
slots need matching Goal, Baby, Time and Seconds labels to appear there.

**Workspace → RescueBonus** runs after each rescue, including the last.
It displays elapsed time rounded up and awards 100 points per whole
second remaining. **Space** or **Return** skips the current stage of
the animation or count. Edit **TravelTicks**, **PointsPerSecond**, the
two key bindings and the Count and Skip sounds on the script. The
panel lives under **StarterGui → HUD → Rescue**. Checkpoint scripts
can read **RescueTicks** and **RescueSeconds** on each rescued goal.

**Workspace → LevelComplete** listens for **Player1.LevelCompleted**.
It fills **StarterGui → Results** by checkpoint slot and adds the
rounded seconds. **BestScore** counts points earned in this level. The
standalone player saves the five rescue times alongside each new best.
A tie keeps the earlier record. The results panel shows the current run's
rescue times and the best score, as in LevelCompleteStartup.
The **Shade** frame fills the viewport with `UDim2.fromScale(1, 1)`.
Its sibling controls stay grouped around the center.
Press **Return** after **ConfirmDelay** ticks (62 by default). The standalone
player follows **NextLevel** within each zone. The title artwork is
an independent ImageLabel. Studio, a blank destination or a missing file
replays the current scene. Under **Levels** in Properties, choose a sibling
scene from the dropdown or type a filename. **(None)** clears the link.

Scripts can call `game:LoadLevel("ORG2.ffs", {Score=player.Score})`.
The destination reads `game.Arrival.Score` during startup. The call returns
true when the player queues a sibling .ffs file. It accepts up to 128 named
numeric values. The supplied GameRules carries score, lives and the next
extra-life threshold forward. Restarting after game over clears them.

Use `game.Session` for numbers that should survive every level change
until the player quits. For example, `game.Session.WaterTicks` tracks
the water cycle. Set a field to nil to remove it. The player carries up
to 128 finite numbers with names of 1–128 bytes across a transition.
It reads the table after the last simulation tick, including callbacks
that run after a script queues the next level. Studio starts each Run
with an empty table.

### Campaign progress

**Workspace → GameRules → Campaign** stores permanent gold ownership by
**Theme** and the best score by **LevelKey**. Change these values when
making an independent campaign. **LevelComplete → ZoneEnd** controls
when the results screen shows the zone's gold award and clears it.
Suburbia follows Lily Islands, Bow Wow Falls, Mower Mania, Spinning Lilies
and Bow Wow Revenge in order. Collecting the gold frog in Spinning Lilies
shows the award there and at the end of Bow Wow Revenge. Replaying the
zone keeps the collectible hidden and gives no second award.

The standalone player automatically writes a numeric save under
`%APPDATA%\Lilypad\Player` for each content folder. Moving the folder
changes the save key. Studio and command-line captures start clean and
keep changes in memory. A malformed save is left untouched.

Lua can call `game:SaveProgress({["Gold.Forest"]=1})` and read
`game.Progress["Gold.Forest"]`. The call returns true after a disk write.
Use up to 4096 finite numeric values with nonempty keys of up to 128
bytes. Scripts select data keys and cannot choose a save file path.

### Caves

Open **Dark Dark Cavern** under **Playable levels** for CAV1. In **Lighting → Darkness**,
edit the minimum and maximum radii in tiles and the decay rate. **Workspace → CaveLight**
controls decay and glow worm pickups. Press **F3** to see the terrain outside the
light while editing the collision grid. Closing the grid restores the light preview.

Select a **Firefly** under **Pickups** to edit its path, segment or speed.
The child script awards points and adds directly to the squared light radii.
The **Spider** meshes under **Entities** carry their own collision squares and
a script that varies the pitch of the footsteps. The light continues to shrink
through deaths and checkpoints. Restarting the level restores its initial radius.

**Frogger Goes Skiing** (CAV3) follows Dark Dark Cavern. Select a **FallBlock**
under **Entities** to edit its invisible collision volume or its **Fall** script.
**Workspace → FrogMovement → FlopMomentum** sets the fraction of velocity
retained each tick after a flop death. The original value is 0.875 here.
Build 71 treats the snails as static even though the level contains paths for them.
Enable **Snail → AuthoredPath → UseAuthoredPath** to try those paths.

**Webs Cavern** (CAV4) ends the zone. Its large firefly has a separate script
for bobbing and buzzing. The vampire bats have editable paths and call timers.

### Reservoir Frogs

Open **Reservoir Frogs** under **Playable levels**. Expand **Workspace → Entities** to select a moving
platform. Edit its **Speed**, starting **Segment** and **Distance**, or open
the referenced path under **Workspace → Paths** to change its route.

* **NuclearBarrel → Eject** holds the map's two registers as IntValues.
  **Tiles** sets the launch distance and **Ticks** the flight time.
  A zero duration drops the rider. The Geiger counter
  and explosion are child sounds. **Burst** controls the model fragments.
* **Crusher → Crush → Motion** uses the map's fixed-point speed (256 units per world
  unit per tick). Direction runs from 0 to 3 for north, east, south and west.
  DelayTicks applies once. The piston reverses after crossing the endpoint.
  **Impact** controls knockback time and the two cooldowns. A rebound
  suppresses additional entity hits until landing. The mesh's **DeathAnimation**
  controls the response to a deadly form square.
* **Weir → Rotate → AngularStep** uses 4096 units per revolution.
  **Slug → Crawl → WaitTicks** controls when the script requests a movement
  sound. A request during the previous sample is skipped. Edit the slug's
  path speed on the mesh itself.
* Edit the flume, weir and recycling sounds under **Workspace → Ambience**.
  **Frog → WaterLighting → Swamp** selects the green drowning tint.

### Suburbia and Retro entities

Expand the script and edit the **Value** of a child. For example,
`script.HornChance.Value` is the denominator for a horn attempt. Setting
it to 0 silences the horn and 1 forces one attempt per cycle. The distance
check still applies. **UseMapGroups** on the vehicle controls both its
script and its exhaust.

* **Traffic** controls **WaitTicks**, **HornChance**, **HornThreshold** and
  **HornOffset**. The original distance command takes two square roots,
  so the default threshold of 20 corresponds to a distance below 400.
* **Mower → Mowing** controls the blade offset and sounds. Select the mower
  mesh to change **DeathAnimation** or its **FormSquare** to edit contact flags.
  The mower consumes a hit on its next update and positions the frog at
  the blade on the following tick.
* **Waterfall → Body** is the original collision box. **Dismount** drops
  the player from a moving platform. **DisplayMesh** keeps these blocks
  editable in Studio while hiding them in Play.
* **Bird → BirdCall** and **Swan → BirdCall** expose the call timing,
  probability and distance settings. The pelican also has a wing sound.
* **GoldFrog → Collect** controls the stationary frog's reward, croak
  response and HUD animation. It is separate from the five checkpoints.

In Retro 2, **Workspace → Entities → Crocodile → Crocodile** controls the
swim and snap actions. Expand the Crocodile mesh and double-click **Tile 0, 3**
to frame the head. Its original flags are Usable and Deadly. Direct contact
plays Flop. Hopping along the body onto that square triggers the grid's
Drown reaction. **CrocHead → Guard** competes with the
bonus fly for a free checkpoint. Edit its warning scale, offsets, timers
and sounds there. The baby stays reachable during the warning. Once the
head takes over, its deadly square triggers Flop on contact. The guard
plays Munch on the next update.

In Retro 3–5, edit **Beaver → Pursue** to change the gap required before a
chase, the bite distance or the duration of the dive. It checks other
entities on the same path. **LogSnake → Snake** references a moving log
and takes its patrol range from both model radii. Its original speed is
in 1/256 units per tick. The runner on the bank uses the path speed instead.

In Retro 5, **GoldFrog → Ride** sets the log and hop timing.
**Collect** awards 1,000 points on contact without adding a checkpoint.
Its icon stays through deaths and replays in the same scene. The original
gold model's unused Sit clip points beyond the stored poses and is omitted
from the exported FMD. The original MWD remains intact.

Each **Workspace → Checkpoints** model has a **Burst** script. Expand it
and edit its value objects. Select matching children across several Burst
scripts to tune them together. **Duration** includes
the final tick at zero scale. **Speed** is in world units per tick, **Lift**
offsets the launch direction upward, and **Gravity** adds vertical speed
each tick. **AngularAcceleration** uses 4096 units per revolution. The
scale is capped at **MaxScale** and reaches 1 at **ShrinkTicks** remaining
with the default cap. Turn off **Interpolate** for discrete 30 Hz motion.
The bonus waits for both the burst and the camera to finish.

**Workspace → ScoreSprites** listens for those awards. It projects the
frog's position once with `workspace.Camera:WorldToViewportPoint(position)` and copies an
ImageLabel from **StarterGui → ScoreImages** into the live HUD. Keep that
template screen disabled. To add a new value, create an ImageLabel named
**Points350** for a 350-point award. Position is relative to the projected
point. **Lifetime** counts ticks and **RiseSpeed** uses HUD offset units per
tick. The default values are 45 and 0.5. Each label fades independently.

Custom scripts can use `local event = game:CreateSignal()` with
`event:connect(callback)` and `event:fire(...)`. A GUI control's
`:Clone(parent)` copies its control subtree into a ScreenGui or control
with fresh button signals. Call `:Destroy()` on the copy to remove it.

## Edit the frog's shadow and jump trail

Expand **Workspace → Frog → Shadow**. Each frame has an **Image** and
signed **Front** and **Back** distances along the frog's heading. Edit
**HalfWidth** on Shadow to change both sides together. The six hop samples
use Rest, Takeoff, Rise, Peak, Rise and Takeoff. A superjump spreads those
samples over 15 ticks. The script splits the shadow at a tile boundary so
each half follows its own slope.

Select **JumpTrail** to move the **Left** and **Right** attachment points
in frog-local coordinates. **Sections** counts saved pairs of points.
**HopTicks** and **SuperTicks** control lifetime. **SectionFade** dims
older segments. Either script can be disabled independently before play.

For custom effects, `local y, cell = game:HeightAt(position)` samples
the collision grid, including water and non-walkable surfaces. Check for
a missing height outside the grid. Submit the effect each tick using
`game:DrawQuad{a,b,c,d, Owner=script, Section=1}`. Supply world positions
in strip order, left and right on the first edge followed by left and
right on the second. Keep each Owner and Section pair stable across ticks
for interpolation. Set **Color** and optional **EndColor** for the two
edges. **Image** accepts a texture path with normalized **V0** and **V1**
limits. **Blend** accepts Opaque, Add, Average, QuarterAdd or Subtract. **Ground**
draws before models and **DepthOffset** changes ordering in two-unit steps.

Set **ScreenOrigin** to a world position to draw a camera-facing shape
at that point. The four corner vectors then give X and Y offsets in the
original 368 × 240 projection, with positive Y pointing down. A change
in camera distance moves the center without resizing the shape.

**Frog → DeathRing** and **BabyFrog → DeathRing** use this for the
eight sections of the original additive flash. **InnerColor** and
**OuterColor** are multiplied by the remaining lifetime each tick.
**Spin** is measured in 4096ths of a turn per gameplay tick.
Call `mesh:PopRing()` from another script to trigger it manually.

Use `mesh:GetFaces()` for a local copy of the current model pose, or
`mesh:GetFaces("",0)` for the first pose. Each face contains three or
four Vector3 positions in strip order, **Colors** per corner, normalized
**UV** vectors, **Blend** and an optional **Image** path. Editing the copy leaves
the shared model intact. Pass three positions to DrawQuad for a triangle,
or four for a quad. **UV** overrides the default rectangle. **Foreground**
draws over the world before the HUD. The checkpoint Burst script shows how
to rotate each polygon about its center and keep its texture attached.

## Organize objects in Explorer

Select a parent and choose **Insert → Folder**, or right-click it and
choose **Insert Folder**. Drag one or more items onto a parent's name
or icon. The highlighted label shows where they will go. Undo restores
the original parents and file order. Scripts must stay under Workspace.
Keep form squares, grid rows, path segments and camera headings with
their owners. Move the whole mesh, path or zone to organize those groups.

Moving meshes into a folder keeps their world coordinates. GUI positions
are relative to their new parent. Explicit object links follow a move.
Check Lua code that uses `script.Parent` or looks up an object by name
when you change its location. Moving a script under a later object can
also change its startup order.

Changing **Collision** to **Checkpoint** assigns a free **Slot** among
siblings. Copies and moves into a folder with conflicting slots take
the first available numbers. Duplicating the entire folder keeps the
numbers inside it. GameRules counts direct children of its Goals folder.
Move a goal out of that folder to exclude it from the rescue count.

## Duplicate and clear objects

Select one or more objects in Explorer or the viewport. Press **Ctrl+D**
to duplicate or **Delete** to clear. Both commands are also available
under **Edit** and on the Explorer context menu. Copies start in place
and stay selected for moving. Children follow their parent, even if you
select both. Each operation is one undo step.

Duplicate a turtle alone to share its path. Select the path as well to
give the copy an independent route. Explicit links inside the selection
follow the copies. Clearing an object still linked from outside the
selection shows the blocking property in the status bar. Lua code that
looks up objects by name is not rewritten or checked.

## Edit movement paths

In a fresh import, open **Workspace → Paths** and double-click a path to
frame its route. Select a segment to isolate it. The preview uses Frogger's
debug drawing conventions for lines (green), arcs (yellow) and splines
(red). Studio draws the last point of a line at its exact endpoint.

Use **Insert → Path → New Path** for a four-tile line at the center of
the editor view. Select a path or one of its segments, then choose
**LineSegment**, **ArcSegment** or **SplineSegment** from that menu to
append at the last endpoint. With no path selected these commands create
a new path. Select the whole path or several segments in Explorer to move
or resize them together. Only selected segments change. Undo restores
the previous coordinates in one step.

New splines use **Start**, **Control1**, **Control2** and **End** in
world coordinates. They advance uniformly in Bézier parameter over
**Length** travel units, so speed along a bend may vary. Imported splines
keep Frogger's original matrix and distance smoothing. Resizing a line
or spline preserves Length. Resizing an arc also scales Length and Pitch
with Radius to retain its sweep.

In Lily Islands, **Path 10** is shared by the first group of turtles.
Select any MeshEntity and choose **Movement → Path**. A new follower
starts at the beginning with Speed zero. Choose a Segment, set Distance
along it and enter Speed in map units per tick. Changing paths resets
Segment and Distance. Editing a path affects every entity assigned to it.

With **AlignToPath** enabled, **ProjectOnLand** follows the first collision
layer and projects the path tangent onto its slopes. The five dogs in
Bow Wow Revenge use this setting. **LocalAlign** uses the previous local
axis to choose the roll reference, following the original moving model code.
Choose **(None)** to detach at the position shown in edit mode.

**Backwards** reverses travel. **Repeat** wraps at either end. With
neither **Repeat** nor **OneShot**, the follower bounces. **OneShot**
takes priority and stops at the endpoint with `AtEnd` true and
`RunnerActive` false. Read `item.PathEvent` during the tick for
`HitStart`, `HitEnd`, `RepeatedStart`, `RepeatedEnd`, `BouncedStart`
or `BouncedEnd`. Call `item:ResetMotion()` to restore the authored
transform, animation and path settings.

Under **Behavior**, **ResetOnDeath** and **ResetOnCheckpoint** decide
which meshes reset during play. A full restart resets every mesh.
Use `item.Reset:connect(function(reason) ... end)` to clear local script
state after all affected meshes have reset. The reason is `"Death"`,
`"Checkpoint"` or `"Restart"`. Visibility stays under script control,
so previously rescued frogs remain collected. In Lily Islands the
pelicans and checkpoint frogs reset on both events. Traffic, logs and turtles
keep moving. In Retro 1 the turtles reset on both events.

Under **Workspace → Entities**, expand a turtle group and its **Turtle**
script. Select a child and edit **Value** in Properties. In Retro 1 the
first Turtle3 and first Turtle2 have **Dives** enabled. Each waits 30 ticks
on the surface and 30 underwater. **Step** sets vertical travel per tick.
**Depth** sets the lowest point. **DrownDepth** sets the depth at which
a rider drowns. Both default to 128 on turtles. Hippos continue to 192
and use separate **DiveStep** and **RiseStep** values.

The other eight Retro 1 groups stay on the surface, as do all 18 Lily
Islands turtles. Suburbia's original records end after the path data.
To add a dive, set **SurfaceTicks** and **SubmergedTicks**, then enable
**Dives**. Under **Actions**, **UseDiveColors** controls underwater shading.
The same children are available from Lua, for example from another script
under the mesh.

```lua
local turtle = script.Parent.Turtle
turtle.SurfaceTicks.Value = 30
turtle.SubmergedTicks.Value = 30
turtle.Dives.Value = true
```

On the mesh, **UseMapGroups** ties the dive cycle to the turtle's presence in the active
map groups. The path continues outside those groups. On entry, the turtle
appears at the first swim pose. **RestartSwim** repeats that pose on the
first script update for Suburbia swimmers. Retro's non-diving turtles
advance immediately. Divers start the surface timer on that first update.
Hippo, Traffic, Mowing, BirdCall, Patrol and Crocodile also use the mesh setting.
After a death or checkpoint, reset runners take their first step before
the new camera view determines which animals appear.

**Workspace → DiveRipples** draws a ripple at each Retro turtle shell
or at the origin of a hippo or Suburbia turtle. Edit its **DelayTicks**
and **FrameTicks** IntValues to change the initial delay and the duration
of each frame, including the three fade steps. The defaults are four and
two ticks respectively. The **Ripple** folder under each animal's script
holds **RippleOffset**, **HalfWidth** and **DepthOffset**. **ShellSpacing** sets the distance
between adjacent ripple centers on multi-shell turtles.

When a vehicle leaves, its engine sound stops and the horn timer resets.
The path keeps advancing. Dogs pause their path when they enter a group and
start their wait there. Turn off **UseMapGroups** to update a script everywhere.

Suburbia fish, cloud platforms and butterflies use **UseMapGroups** on
the mesh itself. Movement continues outside the view, and each new
appearance starts at the authored animation tick. This also gates
platform contact and tongue targeting.

**Workspace → LiveEntities** manages the update order. A script under a
MeshEntity can register its own callbacks. Set **UseMapGroups** to true
on that script to use the camera's active groups.

**LiveEntities → UpdateObjects** connects to the tick after player movement
and before FrogAnimator. This keeps exhaust and idle animation draws in the
original order. `game.Loaded` fires once after all enabled scripts have
started. Hover uses it to register flies with LiveEntities even when the
pickup folder appears earlier in Explorer.

```lua
local age = 0
local function update(tick)
    age = age + 1
end
local function reset()
    age = 0
end
workspace.LiveEntities:Track(script, update, reset)
```

The optional fourth argument runs on entry before the next path step.
Use `workspace.LiveEntities:TrackMesh(script, update, reset, create)`
for a controller that owns the entire mesh, such as Turtle or Crocodile.
This hides the mesh and disables contact outside active groups while the
path keeps advancing. Entry restores **Visible**, **AnimationTick** and **ImageTick** before
calling `create`. For a projected path, `item:BeginPathPose()` places the
mesh on the raw path for that first frame. Ground projection resumes on the
next tick even if the runner is paused. Use `Track` for additional scripts
on the same mesh.

During a tick, query the preceding view with `player:InMapView(position)`
or get the group number with `player:MapViewGroup(position)`, which returns
nil outside the active groups. Edit **Workspace →
MapGroups → MapView** to change the projection half-width (160), half-height
(120), perspective (256), border (768) or group limit (128). These defaults
come from the original camera calculation.

In Retro 1, **Entities → BabyFrog → Ride** controls the passenger on
the small log. Change **Log** to select another platform. **SearchPasses**
counts separate visits to active map groups. At the original value of 2,
the log must leave and come back before the baby appears. Turn off
**UseMapGroups** for immediate placement. Retro 5 uses the same settings
for its gold frog. The ordinary baby reverses at the last tile, hops onto
the player on contact and awards
**RescuePoints** when carried to a checkpoint. The map stores 1,000
in **MapValue**, but the original script awards 500.

In Retro 3, **LogSnake → Snake** keeps moving along its **Log** even
while the log is outside active groups. **Beaver → Pursue** waits at its
starting point for a gap in traffic and stops chasing if its target leaves
the active groups. Turn off **UseMapGroups** on either script to ignore
the target's group. In Lua, `workspace.LiveEntities:IsLive(platform)` checks
the previous path position against the previous view, including platforms
with no script. A platform carrying the player stays active.

Under a car, lorry, truck or mower, open **Exhaust** to move its **Offset**
in model coordinates. To place it visually, right-click **Exhaust** in Explorer
and choose **Move Local Point → Offset**. You can also right-click a
**Vector3Value** under a mesh, including inside a script or folder, and
choose **Move Local Point**. Markers appear for matching names under
meshes. Shift adds points, Ctrl toggles them and dragging a box selects
a group. Drag a Move arrow to adjust the points together. Esc cancels a drag
or leaves point editing. Use this command for vectors that represent positions
relative to the parent mesh.

For world-space offsets, select a **Vector3Value** and set **PointOrigin**
in Properties. Pick a positioned object, a folder containing several
positions, an ObjectValue that points to either, or another linked offset.
Right-click the vector and choose **Move World Offset**. The editor adds
the vector to each origin without applying the parent's rotation or scale.
Choose **(None)** to clear the link. This leaves the vector itself unchanged.

Under **Motion**, **Velocity** and **Spread** set the initial local
motion. **Gravity** changes vertical speed each tick. **Chance** is the
denominator for a puff per tick, **Capacity** limits the particle pool
and **Lifetime** is in ticks. Expand **Appearance** to change the image,
blend mode, size, depth offset or fade step. Disable the script to remove
the effect.

The importer reads each attachment from the model. In Retro the original
map loader also shifts the red truck's second vertex by 32 units on X and
shares it with both cars and the lorry. Each imported instance can be edited
independently. `workspace.LiveEntities:TrackEffect(script, update, reset)`
runs effects after player movement. The final update receives
`closing=true` as its second argument before the pool resets.

**Pickups → BonusFly → VisitCheckpoint** controls a fly that appears
above a random available checkpoint. Catch it with X for 250 points.
Both VisitCheckpoint and Guard read their **Goals** ObjectValue each time
they choose a checkpoint. Point both at the same folder to share slots.
Right-click either script and choose **Move World Offset → Offset**.
Each marker shows the same displacement at a different checkpoint.
Drag one Move arrow to update all five. For the guard, **Advance** starts
at the warning position. Its **PointOrigin** links to **Guard / Offset**.
PointOrigin tells Studio where to display the handles. The script still
controls how the value is applied in play.
Its **WorldSize** setting uses the original 3D sprite dimensions. The
ordinary Lily Islands pickups use the particle sizing formula.

**AlignToPath** uses the full three-dimensional tangent for the model and
its collision form. Turn it off to set Pitch, Yaw and Roll yourself.
Lua can transform vectors between frames with `item:WorldVector(v)` and
`item:LocalVector(v)`. These apply rotation only. Add Position and apply
Scale separately for a world point. AxisX, AxisY and AxisZ are the local
axes in world coordinates, with 4096 representing one unit.

The segment Length is the authored travel distance. Changing endpoints
does not recalculate it. Spline properties preserve the original fixed-point
matrix and four distance intervals. Older levels with numeric path records
still play, but need a fresh import for Explorer path editing.

## Edit model collisions and reactions

In a fresh Lily Islands import, expand **Workspace → Entities → Blue**.
Double-click **Body** to frame the car's collision box. Its Offset and
HalfSize are in the model's local axes. The purple edges follow the original
debug display. A point on the outer boundary does not count as a hit.
The radius check expands for larger boxes. Select **Body** to edit
its reaction. The dog uses its rectangular form and a **Patrol** script
with the wait, fall and bite settings. Edit **Patrol → WaitTicks → Value**
to change the initial delay. In Lua, read it as `script.WaitTicks.Value`.
For a deadly form square, `game.Died:connect(function(player, reason, cause)`
receives the mesh as `cause`. Patrol and Mowing use that reference to
react only to their own hits.

* Select a MeshEntity, then **Insert → CollisionBox** to fit a box to the
  first pose of the chosen action. The script can edit Offset or HalfSize.
  Set the parent Collision to **Trigger** to handle contact in Lua.
* **CollisionSphere** and **CollisionCylinder** fit the chosen action's
  first pose too. Change **RadiusSquared** in Properties or resize with
  the handles. A radius of 128 units has a squared radius of 16384.
  Set **Axis** to X, Y or Z in the model's local frame. A cylinder's
  end handles change **HalfLength**. Side handles keep its base circular.
  As in MRDebugPlotCollPrim, the purple guide shows the enclosing box.
  The actual contact test excludes points on the curved surface and caps.
* **Orientation** turns boxes and cylinders around their own centers.
  Enter X, Y and Z angles in degrees. For example, `0 90 0` turns a
  box sideways without moving its **Offset**. The handles follow the new
  axes. Scripts can set `script.Parent.Body.Orientation = Vector3.new(0,90,0)`.
  For MOF shapes with an extra rotation, **BasisX**, **BasisY** and
  **BasisZ** preserve its original matrix columns (4096 is one unit).
  Orientation is relative to that basis. When volumes overlap, the first
  enabled hit in child order is passed to the touch handler.
* Each volume has a **Reaction**. **Inherit** uses the parent's Collision
  setting. **Deadly** uses the MeshEntity's **DeathAnimation** (default
  Squished) and **Flatten** controls the arcade squish effect. **Bounce**
  launches the player forward using the Jump script's distance and time.
  **Form** leaves the response to scripts, as on waterfalls and crushers.
  Set the parent Collision to **Trigger** for a custom set of volumes.
* Select a volume and use **Insert → Script** to connect to its **Touched**
  event. The handler receives the player, a point in the volume's local
  coordinates and the player's CollisionPoint if available. The level's
  **FormCollision** script fires this event before the MeshEntity's event
  and applies the reaction if the player is still playing. Older levels
  keep the collision logic embedded in their scripts until reimported.
* Set a volume's **Part** to follow an animated FMD part. In Tropical
  Trouble, expand **Workspace → Entities → Plant → Body**. Its offset
  and rotation are local to Part4. The handles follow the part in Studio.
  At runtime, contacts use the last completed pose. Lua can read the
  current pose with `local origin,x,y,z,scale = plant:GetPartFrame("Part4")`.
  The three world axes use 4096 units per unit vector.
* **Insert → CollisionPoint** starts at vertex zero. Set Part to an FMD
  part name or use the whole model with **(Default)**. Vertex is zero-based
  within that part. Changing parts resets it to zero. The frog's Tail and
  Head points come from its original model hilites.
* In the playable template the controller fires
  `item.Touched:connect(function(player, point, shape, contact, square) ... end)`.
  The point is relative to the form or shape. Shape and contact are nil for
  a form hit. The simulation uses the previous completed pose for point
  collision, independently of rendering interpolation.

## Edit water motion

Run Lily Islands or Reservoir Frogs to see the motion. Select
**Workspace → Level Geometry → WaterMotion** to edit its Lua source and
properties. **Insert → Water Motion** adds the same script to another
scene or selects the existing one.

* Select faces to change **Appearance → Draw Behind** and **Environment
  Map**. Draw Behind marks background geometry such as a river bed.
  Environment Map uses camera-relative UVs for reflections.
* On play, **AutoHeight** reads Y from the first corner of the first FT4
  environment face. Turn it off to use **SurfaceHeight**. Positive Y
  points down. Background FT4 and GT4 vertices move only when their Y
  exceeds the surface height plus **Tolerance** (50 by default).
* **StepTicks** holds each displacement step for two ticks by default.
  The 32-step cycle returns every vertex to its starting point after
  64 ticks. **Phase** changes the starting step. **Strength** scales the
  horizontal motion. The renderer interpolates between ticks. The editor
  and collision grid retain the original coordinates.
* A new level starts with its authored vertices and continues the previous
  water phase. A map with no background quads leaves the clock unchanged.
  Retro 2 has background quads but none below the cutoff, so the clock
  advances there even though the geometry stays still.

Scripts under Level Geometry can read `script.Parent.VertexCount` and
`FaceCount`. `GetVertex(i)` and `GetFace(i)` use zero-based mesh indices.
A face exposes Kind, Flags, Material and a Lua list of vertex indices.
`GetLayerVertices("Background","GT4")` returns unique indices in first-use
order. Other layers are **World** and **Environment**. Use
`SetVertexOffset(i, Vector3.new(4,0,0))` to shift a rendered vertex, or
pass nil to remove the offset.

## Edit animated and scrolling textures

**SpriteBillboard** has two layers. **ImageTint** colors the foreground and
**Tint** colors the optional **Glow** behind it. A value of `128 128 128`
leaves the texture unchanged. **BlendMode** and **GlowBlendMode** choose how
each layer combines with the scene. A zero **GlowScale** hides the glow.
Imported pickups have a **PickupGlow** child script that pulses over 16 ticks.
Disable it for a constant size.

**ImageTick** selects a position in both layers' animation timelines.
**ImageStep** accepts fractional and negative rates. Set it to zero when a
script supplies the frame, as the cave fireflies do. For example, a child
Script can play the image backwards at half speed.

```lua
local sprite = script.Parent
sprite.ImageTick = 0
sprite.ImageStep = -0.5
```

Each imported MAP_ANIM has a **UVAnimation** under **Workspace → Level Geometry**.
Double-click **swp5_5** in Reservoir Frogs to frame the faces using that
oil animation. Its **ImageTick** selects a position in the material's
`.anim` timeline. **ImageStep** advances it by one tick per game tick
by default. Try `0.5` for half speed or `-1` for reverse. The texture
preview toolbar uses the same timing as Play. Unlinked materials follow
the level clock.

A child Script can change playback without editing the shared PNGs or
frame list. For example, `script.Parent.ImageStep = 0` holds the current
image while scrolling continues. **Enabled** pauses both counters.

In a fresh import, try **VOL2 → Workspace → Level Geometry → Scroll 2**.
Double-click the animation to frame its linked faces. Run the scene to see
the motion. The position in edit mode uses the authored initial offsets.

* **DeltaU** and **DeltaV** are signed pixel steps per game tick. **Duration**
  is the number of ticks in a cycle. On that tick the counter and offsets
  reset to zero. **Enabled** pauses or resumes the shared counter.
* **OffsetU**, **OffsetV** and **Tick** set the starting state. A child
  script can update these fields or change speed with `script.Parent.DeltaV`.
  This works independently of a PNG or an animated material's frame list.
* Use **Insert → UV Animation** to add a controller. Set its duration and
  step, select faces, then choose **Appearance → UV Animation**. Choose
  **(None)** to unlink them. Several faces can share the same counter.
* The renderer samples the exported PNG rectangle. Two VOLM faces using
  image 1482 scroll beyond its top edge. Those samples clamp to the edge
  because neighboring VRAM rows are outside the exported image.

## Edit the collision grid

Press **F3** or choose **View → Collision Grid**. The overhead map and the
3D overlay edit the same tiles. The rectangle on the map tracks the area
in view. Scroll to zoom the map and middle-drag to pan it.

* **Draw Tiles** (square with a green plus) adds collision on the overhead
  map or in the 3D view. Choose a surface in the legend, then click or drag
  through empty cells. Shift-drag fills a rectangle. Existing tiles are
  skipped. Alt-click a tile to sample its height and surface. Esc cancels
  the stroke and Ctrl+Z undoes the whole stroke.
* **Snap to faces** uses an unlinked, upward-facing polygon whose center
  belongs to that cell and which covers the cell center. When more than
  one matches, **Y** selects the nearest height. Without a match, or with
  snapping off, the new square uses four collision-only corners at **Y**.
  Positive Y is down. Drawing never creates visible terrain. Use **Insert →
  Grid Square** on selected faces to add layers to an occupied cell.
* Click a tile or drag a selection box. Shift adds and Ctrl toggles.
  Double-click a tile to frame it in the viewport. Double-click a surface
  in the legend to select all tiles with that landing behavior.
* Choose a surface in the legend and drag to paint. Shift-drag paints a
  rectangle. Alt-click samples a tile. The bucket fills adjoining tiles
  of the same type in four directions. The green check applies the brush
  to the selection. Esc cancels a stroke and returns to Select.
* Each stroke is one undo step. Painting preserves other flags, including
  soft landings, extended hops, walls and entity directions. Use Properties
  for individual switches or combinations with multiple landing flags.
* **Top layer** shows the last square in each stack. Choose a numbered
  layer to work underneath it. The overlay shows whole tiles at their
  gameplay heights. The chain icon switches to the linked mesh polygons.

In a new Lily Islands import, expand **Workspace → Level Geometry →
Collision Grid**. Each row contains tile stacks. Each stack holds its
collision layers in the original map order. Double-click a stack or a
layer to frame the linked surface. To go the other way, select faces
in wireframe and click **Show collision layers for selected faces**.

* **Surface** references a zero-based face in Level Geometry. Collision-only
  polygons retain their four vertex references. On Play the engine computes
  the surface normal, height and sight obstruction from the current corners.
  **HeightOffset** shifts collision vertically. Positive Y is down.
* **TileX** and **TileZ** set the stack address. Moving a face does not
  move its stack to another tile. **Average** is the authored stack height
  used for cliff checks. **FollowGround** puts the spawn on the top layer.
* **Surface flags** edits individual bits without replacing other flags.
  The grid preserves flags for behaviors that still need a gameplay port.
  **Insert → Grid Square** creates safe, usable layers from selected
  faces, skipping existing links. Undo removes the batch together.
* A script can use `game:StackAt(x,z)` with world coordinates to access the
  actual layer objects. Their Height, SightHeight and Normal are computed
  at load. Old scenes with fixed cell heights still use their saved data.

## Jumping and landing

Expand **Workspace → FrogMovement → Jump** and edit each IntValue in Properties.

* **Timing** sets the normal hop (6 ticks), quick hop (3) and super jump (15).
  A straight jump rolls when the buffered input count exceeds **RollThreshold**.
* **Terrain** sets climb limits in map units. **StepDown** sets the largest
  drop the player can land directly before entering freefall.
* **Points** sets the award for each jump action. Zero skips the score
  event while still firing `game.Jumped`. A custom award needs a matching
  score sprite template to display a popup.
* **Bounce** sets spring distance, flight time and wall rebound time.
  **WallTicks** must be positive and even. The player reverses direction
  halfway through the rebound.

On a GridSquare or FormSquare, enable **Usable** and **Bouncy** and clear
**Safe** to launch the player forward. **BounceTiles** defaults to two and
**BounceTicks** to 15. The original bounce moves at constant velocity,
then snaps to the saved target height on the next tick. **BounceWallNorth**
and **BounceWallEast** instead return the player to the starting tile.

### Sliding terrain

Enable **Usable** and clear **Safe** on a GridSquare, then choose one slide flag.

* **Slippy** follows the slope. On flat ground the frog keeps moving along
  the incoming axis or its facing direction. **GridSlide** controls the
  slope threshold, look-ahead distance and flat travel time.
* **SimpleSlippy** carries the frog forward one tile at a time. Both grid
  modes allow jumping during a slide. The optional **GridSlide → Slipping**
  sound uses the Swamp sample and starts disabled in Lily Islands and Retro.
* **FreeformSlippy** carries momentum across triangle boundaries. Hold a
  direction to steer, accelerate or brake. **FreeSlide** controls steering,
  maximum speed and collision thresholds. **GridSize** is the full collision
  grid extent in world units, centered on the origin.

**FrogMovement → SlideSpray** controls the particles for Slippy and
FreeformSlippy. **Capacity** of zero disables emission.

### Hard landings

Under **Workspace → FrogMovement → FallImpact**, set **SafeFallHeight**
and **StunFallHeight** in map units. On ordinary ground, drops of 513
through 1024 units trigger the Crash animation, **Stunned** sound and a
45-tick stun by default. Higher drops are fatal. The soft grid flag
or a platform's **SoftLanding** skips the impact. On a platform, centering
takes over movement immediately after the impact.

### Moving platform tiles

**Workspace → MapGroups** contains the original group grid origin, row and
column counts, and group dimensions in map units. **FrogMovement → FormCollision**
and **Tongue** search the player's group and its eight neighbors in map order.
Within a group, moving objects take priority over objects with **StaticGroup**
checked. This setting controls ordering only. It does not stop movement.

Use `game:GetColliders()` to list meshes with collision geometry.
`game:Contact(item, position, actor)` checks a single mesh and returns the
local point, box, animated contact point and form square when applicable.
FormCollision checks overlapping objects even after landing on a platform.

Each imported **FormSquare** belongs to one platform. Its X and Z are
zero-based tile coordinates from **BoundsOrigin**. **HeightOffset** changes
the local landing height. Select several tiles in Explorer to highlight
and edit them together. **Insert → FormSquare** adds the first missing tile
on a selected platform. An unlisted tile uses the platform's default safe
surface. To make a hole, clear **Usable**.

**Safe** takes precedence over damage. To make a hazard, clear Safe and
enable **Deadly** or **PopDeath**. **Water** applies to hops on the same
platform. **Soft** suppresses impact on that tile alone. A disabled tile
normally blocks a hop. **BounceWallNorth** lets the frog try the adjacent
world square instead. The raw **Flags** value retains all 16 original bits.
Lua can query a tile with `item:FormSquareAt(localPoint)`. The optional
fifth argument of Touched and fourth argument of game.Landed identify
the tile when present.

**StunTicks** controls the duration. **ShakeAmplitude** is in map units
and **ShakeFrequency** is the total swept angle in units of 4096 per turn.
Set amplitude to zero to keep the camera still. With the **CameraShake**
script under the live Camera enabled, any script can trigger an impact
using `workspace.Camera:Shake(128,45,20480)` or cancel it with
`workspace.Camera:Shake(0,0,0)`. A second shake replaces the first.

## Edit a zone camera

In Play, `workspace.Camera:LookAt(eye, target)` aims the active camera using
world coordinates. It returns right, down and forward vectors in the original
4096-unit scale. The renderer and `game:WorldToScreen(point)` use the same
axes and translation. Changing Position shifts the shot. Changing Yaw,
Pitch or Distance returns to orbit controls. For a custom camera script,
disable CameraController or it will set the shot again on the next tick.

Double-click **Workspace → SpawnLocation → Opening** or **Checkpoint**
to edit a close-up. The spawn point stands in for the frog in the preview.
At a rescue the shot follows the frog relative to the current camera rotation.
Select SpawnLocation and use **Insert → Add Camera** to capture another view.
Under **CameraController**, set the Value of **OpeningCamera** or
**CheckpointCamera** to choose a shot. Clear CheckpointCamera to skip the
zoom. A zone with the checkpoint flag also suppresses it.
GameRules calls `player:ShowCheckpointCamera()` after a successful rescue.
Pass a Camera as the optional argument to override the shot for one rescue.
The method returns false if the shot is missing, unused or suppressed.
To document a method in the Object Browser, put one or more `--- ` comment
lines immediately above the Lua declaration. The summary travels with the
script when you save the level.

**CameraController → Timing** holds the opening sweep, zone transition,
quarter turn and checkpoint durations in ticks (30 per second). Defaults
are 30, 30, 8 and 45. Durations have a one-tick minimum and a quarter turn
can take up to 1024 ticks. **Follow → VerticalStep** caps vertical motion
at 24 map units per tick by default. **SnapDistance** closes the remaining
horizontal gap on each axis when it falls below 5 units (minimum setting 2).

In Explorer, expand **Workspace → CameraZone 2** in Lily Islands and
double-click **Camera** to see the spawn view. Right-drag to aim in place,
middle-drag to pan, hold Shift while middle-dragging for height, or use the
wheel to move along the viewing direction. You can also edit Position,
Pitch, Yaw and Distance in Properties. Esc or **View → Return to Editor
Camera** restores your previous view and keeps the changes. Save the level
to keep them on disk. Entering a camera during Run ends playback.

**Workspace → Camera → CameraRotation** handles the camera's horizontal
axes, platform transfers and rotation snapping. It runs before
**Workspace → CameraController**, which selects zone views and follows
the player. The rotation script uses Frogger's 4096-unit turn and fixed-point
matrix products. It also derives the player's Up direction from the
projected camera axes. Both scripts are embedded in each playable level.

**Insert → CameraZone** creates a zone covering the tile at the center
of the current view, with a Camera matching that view. Minimum and Maximum
are inclusive X and Z world coordinates. Imported CameraRegion children
can further restrict the area. The player stays in the current zone until
leaving it, then takes the first matching enabled zone in Workspace order.
Disable an overlapping zone to try a new one in the same spot.

Right-click a zone or its Camera or CameraRegion in Explorer to add a
child. **Add Camera** uses the first free heading and copies the north
view if available. Otherwise it captures the editor view. **Add CameraRegion**
starts with the selected region's bounds, the first region's bounds, or
the zone bounds for the first region. Edit Minimum and Maximum to shape
the area. A position must fall inside the zone and at least one region
when regions exist.

Double-click a CameraZone or CameraRegion to frame its bounds. The outer
zone uses the selection color and regions use Frogger's green debug lines.
Click a visible edge to select it or drag a box across several outlines.
Move and Resize snap to whole tiles on X and Z. Moving a zone carries its
regions and PreviewOrigin together. Resizing changes only the selected
bounds, so regions beyond the outer zone are clipped during play.
Use Properties for finer adjustments.

* PreviewOrigin places the player reference point for editing only.
  A child Camera's Position is the eye offset from the player. Pitch and
  Yaw are in degrees. Distance sets how far away the look target is.
  The main Workspace.Camera stores the runtime look target.
* Heading 0 is north, 1 east, 2 south and 3 west. A single Camera supplies
  all directions. When a map defines different offsets, edit the matching
  child. Unused directions with zero Distance need a positive value to preview.
* **Direction** offers Free (−1) or a compass heading (0 through 3) on entry.
  **AllowTurnAfterEntry** lets the player turn away from a forced heading.
  **AbsoluteY** treats both Y offsets as world heights. **SkipCheckpointZoom**
  keeps the zone shot on rescue. These switches edit bits 4, 8 and 16 of
  **Flags** and preserve every other bit.
In Lily Islands, `game.Players.Player1.ZoneCamera` refers to the active
child Camera. It is nil during the initial hold and outside camera zones.
A Workspace script can edit its Position, Pitch, Yaw or Distance during
play. The follow camera reads those fields after the transition finishes.
To attach a script directly to a zone or camera, select it before using
**Insert → Script**. Use `script.Parent` to access the selected object.

## Edit and run

Studio's **Run** mode and the player render without a frame cap and request
VSync off. Lua and `.anim` files still advance at 30 ticks per second.
Camera motion, billboards and lighting blend between the two most recent
ticks, so smooth motion trails the simulation by one tick (about 33 ms).
Single steps and `--ticks N --capture image.bmp` show the exact requested tick.

Select a MeshEntity and click the **Model** value under **Data**. Type a
path relative to the level's models folder, such as `sub/turtle.fmd`, or
click **…** to open the Model Browser. **Insert → MeshEntity** opens the
same browser. Search by filename, filter by folder and use the sliders
to rotate and tilt the preview. **Preview animation** plays a clip without
changing the scene. Double-click a thumbnail or choose **OK** to assign it.
Changing models resets the pose index and keeps the current animation if
the replacement supports it. Rebind incompatible collision points first.
Scripts may still refer to clips or parts specific to the previous model.

MeshEntity animations use the original discrete poses by default. To change
all models in Studio and the player, use **Tools → Settings → Rendering →
Model Interpolation**. In **Per Mesh** mode, enable **InterpolateAnimation**
in Properties or set
`script.Parent.InterpolateAnimation = true` in a child script to smooth
rigid part transforms or flipbook vertices between ticks. This leaves
collision timing unchanged.

**ImageTick** selects the position in this mesh's animated materials.
**ImageStep** advances those materials independently of the pose. A child
Script can use `script.Parent.ImageStep = 0` to pause the textures while
the model keeps moving, or `-1` to run them backwards. The original logs
and turtles restart their own ripple images on entry into the camera's
map groups. **DoubleSided** shows both sides of a mesh in Play. Studio
shows both while editing, regardless of this setting.

Choose **Animation** from the FMD action list. Multiple selected models
offer their shared clips. **Poses** counts entries in a clip and **Length
(ticks)** includes the hold time. Set **AnimationPeriod** to 2 for half
speed, or 3 to hold each pose for three simulation ticks. Both 0 and 1
advance every tick, as in MR_ANIM.C. Set **AnimationTick** to preview a
starting pose from zero through pose count minus one. Changing the action
starts at pose zero. **AnimationPhase** in Lua counts elapsed ticks on
that pose. **Playing** pauses both counters.
`ResetMotion()` restores the saved starting pose. A script calling
`Play` takes control of the pose, including the turtle's swim and dive
transitions. Turn **Looped** off to hold the last pose on completion.
Scripts can call `item:Play("Swim")` or `item:Play("Dive", false)`,
start partway through a clip with `item:Play("Swim", true, 2)`,
read `item:GetAnimationLength("Dive")` for the pose count or
`item:GetAnimationDuration("Dive")` for simulation ticks and subscribe with
`item.AnimationEnded:connect(function(action) ... end)`. For the current
world position of a model vertex use `item:GetVertexPosition("Head",26)`.

Use `item:GetAnimations()` and `item:GetPartNames()` to discover the current
model's names in Lua. Each returns an independent, alphabetically sorted array.

```lua
for _, action in ipairs(item:GetAnimations()) do
    print(action, item:GetAnimationLength(action))
end
```

A StringValue whose name ends in `Action` under a MeshEntity, including inside
scripts and folders, gets a clip picker when its value matches a clip. Select
multiple such values to choose from clips shared by all their models. Missing
models and unrecognized names leave the text editable.

* In the editor viewport, hold the right mouse button and drag to orbit.
  WASD or the arrow keys fly along the viewing direction and strafe.
  Flight stays at eight grid squares per second, including diagonals.
  The camera updates every rendered frame. Middle-drag pans the view.
* Scroll or press I/O to zoom. Comma and period turn to the next 45-degree
  heading. Page Up and Page Down tilt in 10-degree steps. Press F in the
  viewport or Explorer to frame the selection, or the whole level if empty.
  **View → Camera** shows the original OpenRBX Camera toolbar. Its Look At
  Object button aims from the current eye position. Zoom Extents frames
  the selection. These controls leave saved shots and gameplay alone.
* Select a scene object in Explorer. Use the Properties toolbar to switch between
  category and alphabetical order. Edit a value directly or expand a vector to
  edit its components. Enter vectors using commas or spaces. Y increases downward.
  Double-click a Script to edit it. Insert adds scripts or billboards to Workspace.
* Select a reference such as **Log** or **Path** and click **…** next to its
  dropdown. **Pick** lets you choose an object in Explorer or the solid
  viewport. For a path, pick a follower to use its route or choose a segment
  in Explorer. Press Esc to cancel. **Show in Explorer** selects the linked
  object. **Focus in View** frames a linked mesh or sprite while keeping
  the original properties open. Selecting a rider script shows its log's
  collision grid and path. Changing **Log** updates these guides immediately.
* Ctrl-click to toggle objects or Shift-click to select a range. Properties
  shows shared fields. A blank value means the objects differ. Entering a value
  applies it to every selected object. Select just one Camera to enter its view.
* In solid view click a mesh or billboard, or drag a rectangle over any
  visible part of several objects. Shift adds and Ctrl toggles. Double-click
  an entity in Explorer to frame it with room for its handles. Move translates
  a group together. Resize scales models and billboards uniformly about the
  opposite side of the selection. Select a CollisionBox in Explorer to move
  it or drag one side in the model's local axes. Escape cancels a drag.
* Moving a path follower changes **PathOffset** without moving other users
  of its Path. Older levels gain this field on the first move. Set it to
  `0 0 0` to put the follower back on the shared route. Scripts can still
  override positions during play, including the player at spawn.
* Vertex, Edge and Face enable wireframe selection. Click an element or drag
  a box to select fully enclosed elements through the mesh. Shift adds to
  the selection and Ctrl toggles membership. Drag an orange Move arrow to
  move shared vertices together. Drag a blue Resize sphere to extrude edges
  or faces. Adjacent faces get walls only around the selection boundary.
  Escape cancels a drag. The pointer tool leaves
  the selection visible without handles. One OpenRBX stud maps to a 256-unit
  Frogger tile for handle placement.
* **Snap** beside Resize toggles grid snapping. The arrow or **Tools → Grid
  Snap** offers steps from 2 to 256 units. Selecting a step turns snapping
  on. Studio remembers the settings. Hold **Alt** through release for a
  single drag with ordinary one-unit precision.
* **Align geometry to world grid** places the side of the selection nearest
  the grabbed handle on a grid line along that axis. All selected vertices
  move together. Switch alignment off to move or extrude in increments
  from the starting position. Object handles use relative increments.
  Camera zones still use whole tiles and imported spline controls retain
  their eight-unit precision. Typed coordinates and offsets stay exact.
* Use Properties to change individual coordinates or enter an offset in **Move by**.
  An offset of `0 -256 0` moves up one grid unit. **Extrude by** takes the same
  kind of offset on an edge or face.
* **Appearance → Color** sets RGB on the selected faces, the ends of selected
  edges on their adjoining faces, or every corner sharing a selected vertex.
  A blank field means the colors differ. Click the color button or enter three
  bytes. On a textured face, `128 128 128` leaves the texture unchanged.
  For a seam, select one face and edit **Corner Colors**. The numbers match
  the UV entries. A flat face switches to Gouraud shading when its corners
  differ. The edit preserves the colors on neighboring faces.
  Use **View → Preview Textures While Editing** to see the shading and
  materials with your selection and handles still active. Toggle it again
  to return to wireframe. Box selection still reaches through the mesh.
  The adjacent playback controls run material frames and UV scrolling at
  30 ticks per second without running level scripts. Enter a tick to pause
  and inspect it. Return to tick zero to see the authored starting offsets.
* Select textured faces and choose **Edit texture coordinates** beside
  **Materials**. Drag numbered corners or select a UV and enter its bytes.
  The dashed line shows the split between the two triangles of a quad.
  Select a frame to inspect an animated material. Rotate, flip and fit
  affect the displayed face unless **Transform all selected faces** is
  checked. **OK** commits the edits together. Environment mapping uses
  camera-relative coordinates and cannot be adjusted with these handles.
* Change **Points** to 3 or 4 to change a face. A fourth point takes an existing
  vertex ID followed by its U and V values. UVs range from 0 through 255.
  **Insert → Material** opens a docked browser. Filter by folder, filename or
  type and click a thumbnail to paint. Choose the selected faces, faces
  connected by shared edges, or faces within a radius of any selected center.
  The animation previews use the same tick durations as playback.
  Opening Materials with a face selected highlights its texture. Right-click
  a thumbnail to **Inspect PNG** or **Edit Animation**.
  Choose **Edit Blend Mask** below the current frame. Highlighted pixels
  use the face's blend mode. Choose **Solid** or **Blend** and drag to
  paint. Shift-click changes every matching RGBA color in that frame.
  Clear pixels stay clear. The mask has its own Undo and Redo. Saving
  changes only the selected PNG's `lpST` chunk and affects every use of
  that PNG, even if you later cancel an animation edit.
  Clear pixels show the checkerboard. Use the filmstrip plus button to
  start a sequence from PNGs. Set each frame's duration in ticks, reorder
  frames and scrub the preview. **Save** updates the shared `.anim` file
  for every level using it. **Save As** makes a separate sequence that you
  can paint onto faces. Asset saves are independent of level Undo.
  **Blend** selects Opaque, Average, Add, Subtract or QuarterAdd. Reimport into a new folder to
  recover original palette transparency and blend modes in older projects.
* Use **Save As** before experimenting. Undo and Redo cover up to 64 scene
  changes, including insertions, camera gestures, properties and mesh edits.
  Each script tab has its own text history.
  F5 runs or resumes, F6 pauses and Shift+F5 resets. During a run or demo,
  press **F11** to toggle fullscreen gameplay in Studio. Reset returns to
  your editor layout. View reopens closed panes.
* The standalone player also supports F11 for fullscreen, P for pause, period
  to step one tick while paused and Escape to exit.

## Scope

The first line of this prototype format is `version_format lilypad 1`. It
shares the planned extension with FrogLord. It cannot open or overwrite a
FrogLord scene as a compatible round trip. The importer exports one editable file for each of
the 34 single-player maps. It keeps the original archive separate.

All nine themes use the same player controller. The exporter
reads the level geometry, vertex colors, texture frame sequences, grid stacks,
line, arc and spline paths, platform forms and the supplied rigid and flipbook
models. FMD v1 keeps named rigid parts, pose transforms, normals,
actions and textured faces. Collision bindings live in the scene.

The sound importer extracts selected effects from the original sound banks.
Exact console mixing, other effects, special cave firefly behavior, exact reset behavior
and the full campaign menu remain unfinished. Random events such as camera
shake depend on the entry seed and the order of active entity updates.
Those can still differ from a console replay.
Moving platforms use the path frame for riding and collision. Support for
model primitives covers boxes, spheres and cylinders, including additional
rotations, per-volume reactions and animated part bindings.
In Tropical Trouble, edit
**Plant → SnapPlant** to change the trigger distance and countdowns,
**Hippo → Hippo** for dive timing or **Ropebridge → RopeBridge** for
the hit count and collapse delay.

### Tropical Trouble finale

After the fifth rescue the camera moves to the temple entrance. The
door rises, the player returns to spawn and the clock stops. Reach
the central gold frog inside the temple to start the plinth sequence.

* **Workspace → Temple** controls the entrance, camera targets, travel
  time, door motion, shake and plinth timing. The eleven original target
  records retain their map times. The active countdowns follow gamesys.C.
  For example, each plinth moves 8 units per tick for 60 ticks because the
  game divides the 512-unit distance before it starts moving.
* Each theme script under **Temple** links a plinth, a stone frog and a
  gold frog in **Entities**. **Theme** reads the corresponding saved frog.
  Toggle **Collected** to preview that theme's
  reveal, or pass a numeric arrival field matching its name, such as
  `{Retro=1, Suburbia=1}`. Enable all eight to open the second door.
  **Route** stores one compass letter per hop. The central frog and
  player routes are under **Temple → ExitSequence**.
* **StarterGui → TempleFade** holds the subtractive fade. Set
  **CreditsLevel** and **OutroLevel** on **ExitSequence** to load an
  installed scene after the ordinary and all-gold endings respectively.
  Both default to the results panel while the credits and movie remain unfinished.

After collecting the central frog, the standalone player redirects future
visits to **Campaign → RevisitLevel**. Open **Tropical Trouble (Revisit)**
directly in Studio to edit JUN2. It has its own map, paths and wildlife,
an open entrance, no checkpoints and a fast start with the clock stopped.
The two maps share the JUN1 record. A higher score in the revisit replaces
the saved checkpoint times with zeroes.

There is one local player with a shared viewport for all screens. Console parity is unverified.
The local source import was exercised here. The retail two-file route still
needs verification with an original US Build 71 pair.

## Build on Windows

Install CMake 3.24+, Ninja, MinGW-w64 with SDL2, Qt 6.8+ for MinGW and
Python 3 with the Windows launcher. In PowerShell run the following from this
directory. The script defaults to MSYS2 MinGW64 and Qt 6.11.0.

```powershell
.\build.ps1
.\build\pc\bin\LilypadStudio.exe
```

For development with a separate original index and C tables, use a new
output directory. This route uses the neighboring source project read-only.

```powershell
py -3 -B tools/install.py build/content --source ..\frogger-psx-main
.\build\pc\bin\LilypadStudio.exe "build/content/maps/SUB1.ffs"
.\build\pc\bin\Lilypad.exe "build/content/maps/SUB1.ffs"
```

## Editor sources

The build fetches the [pinned OpenRBX Studio sources](https://github.com/OpenRBX-org/OpenRBX/tree/66c75cf22671137bfcc4e2c9e9962bfc7fd3065f/Client/Studio)
into the ignored build tree. Studio compiles WhidbeyStyle, PaneCaption,
TreeWidget, WorkspaceTabButtons, ImageManager, Resources and NativeWindow.
It uses the original command art, Run toolbar and Explorer strip. The build
extracts the Qt controls from PropGrid.cpp and the selection caption drawing
from SelectionCaption.cpp. Inspector binds them to Lilypad objects and mesh
elements. The Move and Resize handles use the original AppDraw Quadric mesh
generator with a local OpenGL backend. Handle placement and materials follow
DrawAdorn, HitTest and AdornRbxGfx. The main window and script styling adapt
MainFrm.cpp, RobloxTreeCtrl.cpp and ScriptDoc.cpp. OpenRBX's GPLv3 license
is copied to `OpenRBX-LICENSE` beside the executables.

Additional buttons and Explorer icons use [Silk by Mark James](https://github.com/markjames/famfamfam-silk-icons)
under [CC BY 2.5](https://creativecommons.org/licenses/by/2.5/).
The build includes the attribution in `Silk-CREDITS.txt`.

The original PSX layout constants come from FrogLord's
`psx-retail-usa.cfg`. The map importer and renderer also use the local
project's map structures, PARTICLE.C, game tables and host lighting math.
