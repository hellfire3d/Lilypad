-- score.C AddFrogScore and FROG.C UpdateFrogPowerUps.
local player = game.Players.Player1
local active = player.PowerUps
local effects = {
    auto_hop = { name = "AutoHop", duration = script.AutoHopTicks, pitch = 1 },
    super_tongue = { name = "SuperTongue", duration = script.SuperTongueTicks, pitch = 2 },
    quick_jump = { name = "QuickJump", duration = script.QuickJumpTicks, pitch = 3 },
}

function player:GivePowerUp(kind)
    local effect = effects[kind]
    if not effect then
        return false
    end
    active[effect.name] = math.max(0, effect.duration.Value)
    script.Collect:Play(effect.pitch)
    self.HelpRequested:fire(effect.name, true)
    return true
end

game.PickupEaten:connect(function(item)
    player:GivePowerUp(item.Kind)
end)
game.Respawned:connect(function()
    for name in pairs(active) do
        active[name] = nil
    end
end)

-- Runs after ControlFrog and MoveFrog, before the tongue brings in a fly.
-- Zero is still active until the next update clears the power-up flag.
game.Tick:connect(function()
    for _, effect in pairs(effects) do
        local ticks = active[effect.name]
        if ticks then
            active[effect.name] = ticks > 0 and ticks - 1 or nil
        end
    end
end)
