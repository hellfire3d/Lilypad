-- SCRIPT_CAV_VAMP_BAT. A successful sound branch restarts the script
-- immediately. The wait starts on the first unsuccessful draw.
local bat = script.Parent
local frog = game.Players.Player1.Character
local timer = 0
local function reset()
    timer = 0
end
workspace.LiveEntities:TrackMesh(script, function()
    if timer >= script.WaitTicks.Value then
        timer = 0
    end
    if timer == 0 then
        while script.Chance.Value > 1 and workspace.Random:Next() % script.Chance.Value == 1 do
            local d = frog.Position - bat.Position - bat:WorldVector(script.SoundOffset.Value)
            if math.sqrt(d.X * d.X + d.Y * d.Y) < script.Threshold.Value ^ 2 then
                script.Call:Play()
            end
        end
    end
    timer = timer + 1
end, reset)
