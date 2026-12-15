-- script_sub_road_noise and script_sub_water_noise use the MAP radii.
local sources = script:GetChildren()
local player = game.Players.Player1
player.LevelCompleted:connect(function()
    for _, sound in ipairs(sources) do
        if sound.ClassName == "Sound" then
            sound:Stop()
        end
    end
end)
game.SoundUpdate:connect(function()
    if player.State == "Complete" then
        return
    end
    for _, sound in ipairs(sources) do
        if sound.Parent and sound.ClassName == "Sound" and sound.Position then
            sound:Follow(script.Listener.Value)
        end
    end
end)
