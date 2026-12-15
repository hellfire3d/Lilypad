-- script_jun_hippo and ScriptCBJunHippoDive.
local item = script.Parent
local player = game.Players.Player1
local V = Vector3.new
local calls = script.Calls
local depth
local timer
local phase
local ripple
local tint = item.Tint
local ambient = item.Ambient
local override = item.OverrideAmbient
local function reset()
    depth = 0
    timer = 0
    phase = "Start"
    ripple = nil
    item.Tint = tint
    item.Ambient = ambient
    item.OverrideAmbient = override
    if item.PathPosition then
        item.Position = item.PathPosition
    end
end

reset()
workspace.LiveEntities:TrackMesh(item, function()
    local base = item.PathPosition
    if not script.Dives.Value and phase ~= "Start" and phase ~= "Idle" then
        reset()
    end
    if script.Dives.Value and phase == "Idle" then
        phase = "Start"
    end
    if phase == "Start" then
        -- SCRIPT_JUN_HIPPO_SFX restarts the original script in this
        -- update. A successful branch can roll again before SET_TIMER.
        local chance = calls.CallChance.Value
        while workspace.Random:OneIn(chance) do
            if Vector3.lengthInt(player.Character.Position - base) < calls.CallThreshold.Value ^ 2 then
                script.Call:Play()
            end
            if chance == 1 then
                break
            end
        end
        phase = script.Dives.Value and "Surface" or "Idle"
        timer = 0
    elseif phase == "Down" and depth >= script.Depth.Value then
        phase = "Underwater"
        timer = 0
    elseif phase == "Up" and depth == 0 then
        phase = "Start"
        return
    end
    if not script.Dives.Value then
        if timer >= calls.IdleTicks.Value then
            phase = "Start"
        end
        timer = timer + 1
        return
    end
    if phase == "Surface" and timer >= script.SurfaceTicks.Value then
        phase = "Down"
        ripple = 0
    elseif phase == "Underwater" and timer >= script.SubmergedTicks.Value then
        phase = "Up"
    end
    if phase == "Down" then
        depth = math.min(script.Depth.Value, depth + script.DiveStep.Value)
    elseif phase == "Up" then
        depth = math.max(0, depth - script.RiseStep.Value)
    end
    item.Position = base + V(0, depth, 0)
    if ripple then
        ripple = workspace.DiveRipples:Draw(script, ripple)
    end
    timer = timer + 1
    if not player.OutsideLevel or not player:OutsideLevel(item.Position) then
        item.Tint = V(192 - depth, 192 - depth, math.min(255, 191 + depth))
        item.OverrideAmbient = true
        item.Ambient = V(64, 64, 192)
    end
    if
        depth >= script.DrownDepth.Value
        and player.Motion.support == item
        and not player.Motion.jump
    then
        player:Die("Drown", "Hippo")
    end
end, reset)
