-- ent_sub.c script_sub_swan and script_sub_pelican.
local bird = script.Parent
local frog = game.Players.Player1.Character
local timer = 0
local function reset()
    timer = 0
    if script.Flap then
        script.Flap:Stop()
    end
end
workspace.LiveEntities:TrackMesh(script, function()
    if timer == 0 then
        if script.Flap then
            script.Flap:PlayAt(frog, bird.Position)
        end
        local chance = script.Chance.Value
        while workspace.Random:OneIn(chance) do
            local d = frog.Position
                - bird.Position
                - bird:WorldVector(script.CallOffset.Value * bird.Scale)
            if Vector3.lengthInt(d) < script.Threshold.Value ^ 2 then
                script.Call:Play()
            end
            if chance == 1 then
                break
            end
        end
    end
    if timer >= script.WaitTicks.Value then
        timer = 0
    else
        timer = timer + 1
    end
end, reset)
