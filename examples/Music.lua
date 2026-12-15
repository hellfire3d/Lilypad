-- xalist.c PlayLevelMusic and sound.c DampenMusicVolumeTemporarily.
local track = script.Track
local volume = track.Volume
-- Build 71 starts at volume stage 3 of 8 and ducks to stage 1 (15/47).
local function dampen()
    track.Volume = volume * script.DampedGain.Value
end
game.Players.Player1.TimeoutWarning:connect(dampen)
game.Landed:connect(function(player, support)
    if
        support
        and support.Collision == "Checkpoint"
        and (player.State == "Rescued" or player.State == "Complete")
    then
        dampen()
    end
end)
game.Respawned:connect(function()
    track.Volume = volume
end)
game.Players.Player1.LevelCompleted:connect(function()
    track:Stop()
end)
game.Players.Player1.Restarted:connect(function()
    track:Play()
end)
track:Play()
