-- FROG.C JumpFrog. The controller key is relative to the camera.
local player = game.Players.Player1
local m = player.Motion
local frog = player.Character
local center = m.center
local step = m.step
local unit = m.unit
local div = m.div
local flag = m.flag
local V = Vector3.new
local floor = math.floor
local timing = script.Timing
local terrain = script.Terrain
local rebound = script.Bounce
-- JumpFrog searches the stack in file order. Only the freefall case
-- searches backwards, starting at the top square.
local function destination(p, up, carrier, dir)
    local stack = game:StackAt(p.X, p.Z)
    -- North and east walls belong to the square on their south or west.
    -- Coming back checks every layer in the destination stack.
    if not carrier and m.cell then
        if dir == 0 and flag(m.cell, 16384) or dir == 1 and flag(m.cell, 32768) then
            return "Bounce"
        end
        if stack and dir >= 2 then
            for _, cell in ipairs(stack) do
                if flag(cell, dir == 2 and 16384 or 32768) then
                    return "Bounce"
                end
            end
        end
    end
    if not stack or #stack == 0 then
        return "Fall"
    end
    local lower
    for _, cell in ipairs(stack) do
        if flag(cell, 1) then
            if not carrier and flag(cell, 2048) and p.Y >= cell.Average then
                return "Bounce"
            end
            local dy = cell.Height - p.Y
            if dy >= -up and dy <= terrain.StepDown.Value and not (carrier and flag(cell, 8)) then
                return "Land", cell
            end
            if dy >= 0 then
                lower = cell
            end
        elseif carrier then
            return "Blocked"
        end
    end
    -- JumpFrog clears the target square when leaving a form. The stack
    -- under the rider can change several times before the last jump tick.
    if carrier then
        return "Fall"
    end
    if lower then
        return "Fall", lower
    end
    return "Blocked"
end

local function jumpAction(high, old)
    if high then
        return "SuperJump"
    end
    if player.PowerUps.QuickJump then
        return "SuperHop"
    end
    if player.PowerUps.AutoHop then
        return "AutoHop"
    end
    if m.dir == old and m.perfect > timing.RollThreshold.Value then
        m.perfect = 0
        return "Roll"
    end
    return "Hop"
end

function m:beginHop(key, high, options)
    local bounce = options and options.Bounce
    local scriptTicks = options and options.Ticks
    local forced = bounce or (options and options.Forced)
    local tiles = bounce and rebound.BounceTiles.Value or (options and options.Tiles) or 1
    local p = frog.Position
    local carrier = self.support
    local old = self.dir
    local dir = (key + player.View.quarter) % 4
    -- A slide setup writes fr_grid_x/z before the first movement tick.
    local grid = scriptTicks and self.jump and self.jump.goal
        or self.slide and self.slide.pending and self.slide.goal
        or p
    local goal = V(center(grid.X), p.Y, center(grid.Z)) + step[dir] * tiles
    local up = high and terrain.SuperHeight.Value
        or forced and 32767
        or flag(self.cell, 512) and terrain.ExtendedHeight.Value
        or terrain.HopHeight.Value
    local mode
    local cell
    local localGoal
    self.dir = dir
    if carrier and not carrier.NoEntityAngle then
        self.dir = (key + self.angle) % 4
        localGoal = self.localCenter + step[self.dir] * tiles
        local o = carrier.BoundsOrigin
        local b = carrier.BoundsSize
        if
            localGoal.X >= o.X
            and localGoal.X < o.X + b.X
            and localGoal.Z >= o.Z
            and localGoal.Z < o.Z + b.Z
        then
            local square = carrier:FormSquareAt(localGoal)
            if not square or flag(square, 1) then
                mode = "OnForm"
                localGoal = V(localGoal.X, o.Y + (square and square.HeightOffset or 0), localGoal.Z)
            elseif not flag(square, 16384) then
                mode = "Blocked"
            end
        end
    elseif carrier then
        goal = p + step[dir] * tiles
        self.targetY = goal.Y
    end
    if not mode then
        mode, cell = destination(goal, up, carrier, dir)
    end
    -- JumpFrog's forced fallback only applies to a ground stack.
    if mode == "Blocked" and forced and not carrier then
        mode = "Fall"
    end
    if mode == "Blocked" then
        if carrier then
            self.speed = V(0, 0, 0)
            local z = step[self.dir] * 16
            self.relative = { x = V(z.Z, 0, -z.X), z = z }
        else
            self:groundMatrix()
        end
        player.AnimationRequested:fire("Ouch")
        return
    end
    self.slide = nil
    -- UpdateCamera and UpdateFrogEffects use the normal or super timeline
    -- even when a power-up or ejection supplies a different flight time.
    local duration = high and timing.SuperTicks.Value or timing.HopTicks.Value
    local ticks = scriptTicks
        or bounce and rebound.BounceTicks.Value
        or high and duration
        or player.PowerUps.QuickJump and timing.QuickHopTicks.Value
        or duration
    assert(
        duration >= 1 and duration == floor(duration) and ticks >= 1 and ticks == floor(ticks),
        "Jump duration must be a positive whole number"
    )
    local start = self.pos
    if mode ~= "Bounce" then
        self.oldY = self.y
    end
    self.y = p.Y
    if mode == "Land" then
        self.dir = dir
        self.y = cell.Height
        goal = V(center(goal.X), self.y, center(goal.Z))
    elseif mode == "Bounce" then
        ticks = rebound.WallTicks.Value
        cell = self.cell
        self.y = self.cell.Height
        assert(ticks >= 2 and ticks % 2 == 0, "WallTicks must be a positive even number")
        p = V(center(p.X), self.oldY, center(p.Z))
    elseif localGoal then
        start = self.offset
        goal = localGoal
        self.targetY = goal.Y
        if mode == "OnForm" then
            self.y = carrier.Position.Y + carrier:WorldVector(V(0, goal.Y, 0)).Y * carrier.Scale
        end
    elseif carrier then
        m:detach()
        self.dir = dir
    end
    self.forbidden = carrier
    self.cell = cell
    self.speed = V(
        div(goal.X * unit - start.X, ticks),
        div((self.y - p.Y) * unit, ticks + 1) - 8 * unit * (ticks + 1),
        div(goal.Z * unit - start.Z, ticks)
    )
    if bounce then
        -- SetFrogUserMode sets BOUNCE after JumpFrog computes the velocity.
        -- Ground jumps write target X/Z only, leaving the previous target Y.
        self.jump = nil
        self.spring = { left = ticks, goal = V(goal.X, self.targetY, goal.Z) }
    else
        self.jump = {
            mode = mode,
            goal = mode == "Bounce" and p or goal,
            left = ticks,
            high = high,
            duration = duration,
            reverseAt = mode == "Bounce" and ticks / 2 or nil,
            scripted = scriptTicks ~= nil,
        }
    end
    if mode == "Bounce" then
        player.AnimationRequested:fire("Hop")
        return
    end
    local action = jumpAction(high, old)
    player.AnimationRequested:fire(action)
    game.Jumped:fire(player, high, script.Points[action].Value)
end

-- FROGUSER.C FroguserBounceSetup and FroguserBounceMovement.
function m:launchBounce()
    assert(
        rebound.BounceTiles.Value >= 1 and rebound.BounceTiles.Value == floor(rebound.BounceTiles.Value),
        "BounceTiles must be a positive whole number"
    )
    self:beginHop((self.dir - player.View.quarter) % 4, false, { Bounce = true })
end

function m:advanceBounce()
    local b = self.spring
    if b.left > 0 then
        self.pos = self.pos + self.speed
        b.left = b.left - 1
        return
    end
    self.spring = nil
    self.pos = b.goal * unit
    frog.Position = b.goal
    self.y = b.goal.Y
    self.oldY = b.goal.Y
    player.AnimationRequested:fire("Pant")
    self:react(self.cell)
    if player.State == "Playing" then
        game.Landed:fire(player, nil)
    end
end
