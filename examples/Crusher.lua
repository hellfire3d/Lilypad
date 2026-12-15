-- ent_swp.c ENTSTRSwpUpdateCrusher. Delay applies only on creation.
-- The piston reverses after passing an endpoint, retaining the overshoot.
local press = script.Parent
local player = game.Players.Player1
local origin = press.Position
local motion = script.Motion
local impact = script.Impact
local delay = motion.DelayTicks.Value
local travel = 0
local sign = 1
local cooldown = 0
local V = Vector3.new
local floor = math.floor
press.Reset:connect(function()
    delay = motion.DelayTicks.Value
    travel = 0
    sign = 1
    cooldown = 0
end)
game.Tick:connect(function()
    if cooldown > 0 then
        cooldown = cooldown - 1
    end
    if delay >= 0 then
        delay = delay - 1
    else
        travel = travel + sign * floor(motion.Speed.Value / 256)
        if sign == 1 and travel > motion.Distance.Value then
            sign = -1
        elseif sign == -1 and travel < 0 then
            sign = 1
        end
        local axis =
            assert(player.Motion.step[motion.Direction.Value], "Crusher Direction must be 0 through 3")
        press.Position = origin + axis * (travel / 256)
    end
    if player.State == "Complete" then
        script.Motor:Stop()
    else
        script.Motor:Follow(player.Character, press.Position)
    end
end)

-- SwpCrusherCallback checks the deadly form after pushing off the primitive.
press.Touched:connect(function(actor, point, shape, contact, square)
    if actor.State ~= "Playing" then
        return
    end
    local m = actor.Motion
    local frog = actor.Character
    if shape then
        if shape.Reaction ~= "Form" then
            return
        end
        if cooldown > 0 then
            return
        end
        cooldown = impact.Cooldown.Value
        local v = m.speed
        local p = frog.Position
        local dir = (m.dir + 2) % 4
        local target = m.jump and m.jump.goal or p
        if v.X ~= 0 or v.Z ~= 0 then
            target = p
            if math.abs(v.X) > math.abs(v.Z) then
                dir = v.X > 0 and 3 or 1
            else
                dir = v.Z > 0 and 2 or 0
            end
        end
        local goal = V(m.center(target.X), 0, m.center(target.Z)) + m.step[dir]
        -- SwpCrusherCallback keeps the grid_square pointer at the first layer.
        local stack = game:StackAt(goal.X, goal.Z)
        local cell = stack and stack[1]
        if m.flag(cell, 1) then
            local n = impact.Ticks.Value
            local unit = m.unit
            assert(n > 0, "Crusher impact duration must be positive")
            local x = m.div(goal.X * unit - m.pos.X, n)
            local z = m.div(goal.Z * unit - m.pos.Z, n)
            m.cell = cell
            if m.slide or m.freeSlide or m.roll or m.spring or (m.jump and m.jump.mode == "Bounce") then
                goal = V(goal.X, cell.Height, goal.Z)
                m.targetY = cell.Height
                if m.roll then
                    m.roll.left = n
                    m.roll.target = goal * unit
                elseif not m.freeSlide then
                    local state = m.slide or m.spring or m.jump
                    state.left = n
                    state.goal = goal
                end
                m.speed = V(x, m.div(cell.Height * unit - m.pos.Y, n), z)
                cooldown = impact.SlideCooldown.Value
            else
                m.dir = dir
                m.oldY = m.y
                m.forbidden = press
                m.speed = V(x, m.div((m.y - p.Y) * unit, n + 1) - 8 * unit * (n + 1), z)
                m.jump = { mode = "Land", left = n, duration = n, goal = goal, fromPrimitive = true }
                frog.Position = p + V(floor(x / 32768), 0, floor(z / 32768))
            end
        end
        local q = press:LocalVector(frog.Position - press.Position) * (1 / press.Scale)
        local o = press.BoundsOrigin
        local b = press.BoundsSize
        if
            q.Y < o.Y
            or q.Y > o.Y + b.Y
            or q.X <= o.X
            or q.X >= o.X + b.X
            or q.Z <= o.Z
            or q.Z >= o.Z + b.Z
        then
            return
        end
        square = press:FormSquareAt(q)
    end
    if square and m.flag(square, 4) then
        actor:Die(press.DeathAnimation)
    end
end)
