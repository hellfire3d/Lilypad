-- FROG.C UpdateFrogBaseColour. FrogKill sets MUST_DIE first. The
-- following ControlFrog enters Dying, then MoveFrog advances the depth.
local frog = script.Parent
local V = Vector3.new
local floor = math.floor
local max = math.max
local saved
game.Died:connect(function(player, reason)
    if player.Character ~= frog or reason ~= "Drown" then
        return
    end
    saved = {
        tint = frog.Tint,
        ambient = frog.Ambient,
        override = frog.OverrideAmbient,
        surface = player.Motion.oldY,
        pending = true,
    }
end)
game.PostSimulation:connect(function()
    if not saved then
        return
    end
    if saved.pending then
        saved.pending = false
        return
    end
    local depth = frog.Position.Y - saved.surface
    local red = max(0, floor(-depth / 32))
    local green
    local blue
    if script.Swamp.Value then
        green = max(0, 128 + floor(depth / 16))
        blue = max(0, 32 + floor(-depth / 16))
    else
        green = max(0, 64 + floor(-depth / 16))
        blue = max(0, 192 + floor(-depth / 16))
    end
    frog.OverrideAmbient = true
    frog.Ambient = script.Ambient.Value
    frog.Tint = V(red % 256, green % 256, blue % 256)
end)
game.Respawned:connect(function()
    if not saved then
        return
    end
    frog.Tint = saved.tint
    frog.Ambient = saved.ambient
    frog.OverrideAmbient = saved.override
    saved = nil
end)
