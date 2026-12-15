-- SwpCrusherCallback uses the intended grid square for Jungle doors.
local door = script.Parent
local V = Vector3.new
door.Touched:connect(function(player, point, shape)
    if not shape or shape.Reaction ~= "Form" or player.State ~= "Playing" then
        return
    end
    local m = player.Motion
    local frog = player.Character
    local p = frog.Position
    local dir = (m.dir + 2) % 4
    local target = m.jump and m.jump.goal or p
    local goal = V(m.center(target.X), 0, m.center(target.Z)) + m.step[dir]
    for _, cell in ipairs(game:StackAt(goal.X, goal.Z) or {}) do
        if m.flag(cell, 1) then
            local n = script.Ticks.Value
            local unit = m.unit
            m.dir = dir
            m.cell = cell
            m.oldY = m.y
            m.forbidden = door
            m.speed = V(
                m.div(goal.X * unit - m.pos.X, n),
                m.div((m.y - p.Y) * unit, n + 1) - 8 * unit * (n + 1),
                m.div(goal.Z * unit - m.pos.Z, n)
            )
            m.jump = { mode = "Land", left = n, duration = n, goal = goal }
            frog.Position = p + V(math.floor(m.speed.X / 32768), 0, math.floor(m.speed.Z / 32768))
            return
        end
    end
end)
