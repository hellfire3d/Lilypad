-- GenBlockFallCollPrimCallback selects the first deadly layer below the
-- current tile. Its velocity shifts round negative values down.
script.Parent.Touched:connect(function(player, point, box)
    if player.State ~= "Playing" or not box or box.Reaction ~= "Form" then
        return
    end
    local m = player.Motion
    if m.jump and m.jump.fromPrimitive then
        return
    end
    local p = player.Character.Position
    for _, cell in ipairs(game:StackAt(p.X, p.Z) or {}) do
        if m.flag(cell, 4) then
            m:detach()
            local v = m.speed
            m.speed = Vector3.new(math.floor(v.X / 2), v.Y, math.floor(v.Z / 2))
            m.jump = { mode = "Freefall", falling = true, fromPrimitive = true }
            m.cell = cell
            m.forbidden = script.Parent
            m.slide = nil
            m.freeSlide = nil
            m.roll = nil
            m.spring = nil
            return
        end
    end
end)
