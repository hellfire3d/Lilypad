-- ent_org.c script_turtle and ent_sub.c ScriptCBDiveColourChange.
local item = script.Parent
local player = game.Players.Player1
local actions = script.Actions
local surface = script.Surfacing
local V = Vector3.new
local floor = math.floor
local phase
local timer
local depth
local ripple
local start = item.Position
local tint = item.Tint
local ambient = item.Ambient
local override = item.OverrideAmbient
local function reset()
    phase = "Start"
    timer = 0
    depth = 0
    ripple = nil
    item.Tint = tint
    item.Ambient = ambient
    item.OverrideAmbient = override
    item.Position = item.PathPosition or start
end
reset()
-- CreateMapGroups creates a fresh flipbook after animation has advanced.
-- The path runner continues even while the live turtle is absent.
local function create()
    item:Play(actions.SwimAction.Value)
end
item.Landed:connect(function()
    wait(1)
    script.Thud:Play()
    script.Splash:Play()
end)

local function cycle(base)
    if phase == "Start" or phase == "Idle" then
        item:Play(actions.SwimAction.Value)
        phase = "Surface"
        timer = 0
    elseif phase == "Down" and depth >= script.Depth.Value then
        item:Play(actions.SwimAction.Value)
        phase = "Submerged"
        timer = 0
    elseif phase == "Up" and depth <= 0 then
        local d = player.Character.Position - base - item:WorldVector(surface.SurfaceOffset.Value)
        if Vector3.lengthInt(d) < surface.SurfaceThreshold.Value ^ 2 then
            script.Surface:Play()
        end
        phase = "Start" -- ENDLOOP yields until the next entity update.
        return
    end
    if phase == "Surface" and timer >= script.SurfaceTicks.Value then
        phase = "Down"
        ripple = 0
        item:Play(actions.DiveAction.Value)
        script.Dive:PlayAt(player.Character, base)
    elseif phase == "Submerged" and timer >= script.SubmergedTicks.Value then
        phase = "Up"
        item:Play(actions.DiveAction.Value)
    end
    if phase == "Down" then
        depth = math.min(script.Depth.Value, depth + script.Step.Value)
    elseif phase == "Up" then
        depth = math.max(0, depth - script.Step.Value)
    end
    timer = timer + 1
end

workspace.LiveEntities:TrackMesh(item, function()
    if script.Dives.Value then
        local base = item.PathPosition or start
        cycle(base)
        item.Position = base + V(0, depth, 0)
        if ripple then
            ripple = workspace.DiveRipples:Draw(script, ripple)
        end
        local m = player.Motion
        if depth >= script.DrownDepth.Value and m.support == item and not m.jump then
            player:Die("Drown", "Turtle")
        end
    elseif phase ~= "Start" and phase ~= "Idle" then
        reset()
        item:Play(actions.SwimAction.Value)
        phase = "Idle"
    elseif phase == "Start" and actions.RestartSwim.Value then
        -- SCRIPT_SUB_TURTLE sets the action on the first script update.
        item:Play(actions.SwimAction.Value)
        phase = "Idle"
    end
    if
        actions.UseDiveColors.Value and not (player.OutsideLevel and player:OutsideLevel(item.Position))
    then
        item.Tint = V(128 - depth, 128 + floor(-depth / 2), 127 + depth)
        item.OverrideAmbient = true
        item.Ambient = V(64, 64, 192)
    end
end, reset, create)
