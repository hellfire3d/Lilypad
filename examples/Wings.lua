-- script_sub_small_bird requests a fresh single voice after each sample.
local bird = script.Parent
local sound = script.Flap
local nextTick = 0
bird.Reset:connect(function()
    sound:Stop()
    nextTick = 0
end)
game.PostSimulation:connect(function(tick)
    if
        bird.Parent
        and tick >= nextTick
        and sound:PlayAt(game.Players.Player1.Character, bird.Position)
    then
        nextTick = tick + (sound.Looped and 1 or sound.RepeatTicks)
    end
end)
