-- ent_jun.c moving calls, traffic impact and piranha lighting.
local item = script.Parent
local player = game.Players.Player1
local timer = 0
item.Reset:connect(function()
    timer = 0
end)
item.Touched:connect(function(who, point, shape)
    if script.Impact then
        wait(1)
        script.Impact:Play()
    end
end)
local function call(sound)
    if
        workspace.Random:OneIn(script.CallChance.Value)
        and Vector3.lengthInt(player.Character.Position - item.Position)
            < script.CallThreshold.Value ^ 2
    then
        sound:Play()
    end
end
game.Tick:connect(function()
    if not item.Parent then
        return
    end
    if script.WaterTint then
        local water = item.PathPosition.Y == 0
        item.Tint = water and script.WaterTint.Value or Vector3.new(128, 128, 128)
        item.OverrideAmbient = true
        item.Ambient = water and script.WaterAmbient.Value or script.AirAmbient.Value
    end
    if script.Moving then
        script.Moving:Follow(player.Character, item.Position)
    end
    if script.Call then
        if timer == 0 then
            call(script.Call)
        end
        if timer >= script.WaitTicks.Value then
            if script.Scream then
                call(script.Scream)
            end
            timer = 0
        else
            timer = timer + 1
        end
    end
end)
