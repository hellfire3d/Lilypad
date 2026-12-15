-- score.C AddFrogScore, ENTITY.C ResetEntities and FROG.C UpdateFrogPowerUps.
local player = game.Players.Player1
local sizes = { fly_min = "Small", fly_med = "Medium", fly_max = "Large" }
local acceleration = 0
local rising = true

game.Respawned:connect(function()
    acceleration = 0
    rising = true
    player.PowerUps.TimerSpeed = nil
    for _, fly in ipairs(workspace:GetDescendants()) do
        if
            (fly.ClassName == "SpriteBillboard" or fly.ClassName == "MeshEntity") and sizes[fly.Kind]
        then
            fly.Visible = true
        end
    end
end)

game.PickupEaten:connect(function(item)
    local size = sizes[item.Kind]
    if size then
        local ticks = math.floor(script[size .. "Seconds"].Value * 30)
        player.Time = math.min(script.MaxSeconds.Value * 30, player.Time + ticks)
        player.ScoreAwarded:fire(size .. "Time", player.Character.Position)
    elseif item.Kind == "black_time" then
        player.PowerUps.TimerSpeed = true
        player.HelpRequested:fire("LoseTime", true)
        script.LoseTime:Play()
    end
end)

-- Speed and acceleration are signed 16.16. The descending half compares
-- against -GAME_TIMER_DEFAULT, independently of the positive ramp limit.
game.Tick:connect(function()
    if not player.PowerUps.TimerSpeed then
        return
    end
    if rising then
        if acceleration <= script.RampLimit.Value then
            acceleration = acceleration + script.RampStep.Value
        else
            rising = false
            acceleration = 0
        end
    elseif acceleration >= -65536 then
        acceleration = acceleration - script.RampStep.Value
    else
        rising = true
    end
    player.TimerSpeed = player.TimerSpeed + acceleration
    if player.TimerSpeed < 65536 then
        player.TimerSpeed = 65536
        player.PowerUps.TimerSpeed = nil
    end
end)
