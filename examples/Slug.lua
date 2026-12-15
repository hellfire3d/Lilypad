-- script_swp_snail waits on the script timer between movement sounds.
local slug = script.Parent
local player = game.Players.Player1
local timer = 0
local available = 0
local sound = script.Move
slug.Reset:connect(function()
    timer = 0
    available = 0
    sound:Stop()
end)
game.Tick:connect(function(tick)
    -- ENTSCR_PLAY_MOVING_SOUND ignores a request while le_moving_sound
    -- is occupied. The sample can outlast a full timer cycle.
    if timer == 0 and tick >= available and sound:PlayAt(player.Character, slug.Position) then
        available = tick + (sound.Looped and 1 or sound.RepeatTicks)
    end
    if timer >= script.WaitTicks.Value then
        timer = 0
    else
        timer = timer + 1
    end
end)
