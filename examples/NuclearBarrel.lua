-- script_swp_nuclear_barrel_waiting reads two registers after PATH_INFO.
-- ENTSCR_EJECT_FROG passes them to JumpFrog as grid delta and duration.
local barrel = script.Parent
local player = game.Players.Player1
local spent = false
local initial = barrel.Visible
barrel.Reset:connect(function()
    spent = false
    barrel.Visible = initial
    script.Geiger:Stop()
end)
game.Tick:connect(function()
    if spent or player.State == "Complete" then
        script.Geiger:Stop()
        return
    end
    script.Geiger:Follow(player.Character, barrel.Position)
end)
barrel.Landed:connect(function(rider)
    wait(1)
    local m = rider.Motion
    if spent or m.support ~= barrel or rider.State ~= "Playing" then
        return
    end
    spent = true
    script.Explode:Play()
    script.Geiger:Stop()
    local ticks = script.Ticks.Value
    local tiles = script.Tiles.Value
    if ticks == 0 then
        m:detach()
        m.speed = Vector3.new(0, 0, 0)
        m.jump = { mode = "Freefall", falling = true }
        rider.AnimationRequested:fire("Freefall")
    else
        m:beginHop((m.dir - m.angle) % 4, false, { Forced = true, Tiles = tiles, Ticks = ticks })
    end
    barrel.Visible = false
    barrel:BurstFaces()
end)
