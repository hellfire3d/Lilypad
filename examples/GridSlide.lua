-- FROGUSER.C FroguserSlippingLandGrid and FroguserSlippingSimpleLandGrid.
local player = game.Players.Player1
local m = player.Motion
local frog = player.Character
local V = Vector3.new
local floor = math.floor
local abs = math.abs
-- FrogSlopeSpeeds1 and FrogSlopeSpeeds2 are identical in Build 71.
local ticks = { 1, 1, 2, 2, 3, 3, 4, 4, 5 }
local playing = false
game.PostSimulation:connect(function()
    local sound = script.Slipping
    if not sound then
        return
    end
    local active = player.State == "Playing"
        and m.slide ~= nil
        and not m.slide.blocked
        and sound.Enabled
    if active and not playing then
        sound:Play()
    elseif playing and not active then
        sound:Stop()
    end
    playing = active
end)
local function choose(p, x, z, up, down)
    for _, cell in ipairs(game:StackAt(x, z) or {}) do
        local delta = cell.Height - p.Y
        if m.flag(cell, 1) and delta >= -up and delta <= down then
            return cell
        end
    end
end
local function sign(n)
    return n > 0 and 1 or n < 0 and -1 or 0
end
local function downhill(normal)
    local x = abs(normal.X) > script.MinSlope.Value and sign(normal.X) or 0
    local z = abs(normal.Z) > script.MinSlope.Value and sign(normal.Z) or 0
    if x ~= 0 or z ~= 0 then
        return V(x * 256, 0, z * 256), ticks[math.min(8, math.max(0, floor(-normal.Y / 512))) + 1]
    end
    if m.speed.X ~= 0 then
        return V(sign(m.speed.X) * 256, 0, 0), script.FlatTicks.Value
    end
    if m.speed.Z ~= 0 then
        return V(0, 0, sign(m.speed.Z) * 256), script.FlatTicks.Value
    end
    return m.step[m.dir], script.FlatTicks.Value
end

function m:beginGridSlide(simple)
    local p = frog.Position
    local origin = p
    local step = self.step[self.dir]
    local n = script.FlatTicks.Value
    if not simple then
        local ahead = p + frog:WorldVector(V(0, 0, script.LookAhead.Value))
        local cell = choose(p, ahead.X, ahead.Z, script.ProbeHeight.Value, script.ProbeHeight.Value)
        if cell then
            origin = ahead
            self.cell = cell
        end
        if not self.cell then
            return
        end
        step, n = downhill(self.cell.Normal)
    end
    local x = self.center(origin.X) + step.X
    local z = self.center(origin.Z) + step.Z
    local cell = choose(
        p,
        x,
        z,
        simple and script.ProbeHeight.Value or script.StepUp.Value,
        script.StepDown.Value
    )
    self.stun = 0
    if not cell then
        self.targetY = p.Y
        self.slide = { left = 0, goal = p, blocked = true }
        if not simple then
            self.speed = V(0, 0, 0)
        end
        return
    end
    assert(n > 0 and n == floor(n), "FlatTicks must be a positive integer")
    local goal = V(x, cell.Height, z)
    local delta = goal * self.unit - self.pos
    self.speed = V(self.div(delta.X, n), self.div(delta.Y, n), self.div(delta.Z, n))
    self.cell = cell
    self.targetY = goal.Y
    self.slide = { left = n, goal = goal, spray = not simple, pending = true }
    player.AnimationRequested:fire("Slip")
end

function m:advanceGridSlide()
    local slide = self.slide
    if slide.left > 0 then
        -- MoveFrog publishes the actual tile after integrating velocity.
        slide.pending = nil
        self.pos = self.pos + self.speed
        slide.left = slide.left - 1
        self:groundMatrix()
        return
    end
    self.slide = nil
    self.pos = slide.goal * self.unit
    frog.Position = slide.goal
    self.y = slide.goal.Y
    self.oldY = slide.goal.Y
    player.AnimationRequested:fire("Pant")
    self:react(self.cell)
end
