-- FROGUSER.C FroguserSlippingLandNonGrid. Speed is signed 16.16.
local player = game.Players.Player1
local frog = player.Character
local m = player.Motion
local V = Vector3.new
local abs = math.abs
local floor = math.floor
local unit = m.unit
local flag = m.flag

function m:beginFreeSlide()
    local delta = self.pos - (self.previous or self.pos)
    self.speed = V(delta.X, 0, delta.Z)
    self.freeSlide = true
    self.stun = 0
end

local function brake(speed, n)
    if n == 0 then
        return speed
    end
    local result = speed + n * 8192
    if speed > 0 then
        return math.max(0, result)
    end
    return math.min(0, result)
end

function m:steer(key)
    local u = (key + player.View.quarter - self.dir) % 4
    local s = self.speed
    if u == 2 then
        local v = frog:WorldVector(V(0, 0, -script.Brake.Value))
        self.speed = V(brake(s.X, v.X), s.Y, brake(s.Z, v.Z))
        return
    end
    local v
    if u == 0 then
        v = frog:WorldVector(V(0, 0, script.Thrust.Value))
        local n = self.cell.Normal
        if v.X * n.X < 0 then
            v.X = 0
        end
        if v.Z * n.Z < 0 then
            v.Z = 0
        end
    else
        v = frog:WorldVector(V(u == 1 and script.Steering.Value or -script.Steering.Value, 0, 0))
        local action = u == 1 and "SlipRight" or "SlipLeft"
        if frog.Animation ~= action then
            player.AnimationRequested:fire(action)
        end
    end
    self.speed = s + V(v.X, 0, v.Z) * 16384
end

local function accelerate(speed, slope, normal)
    if speed > 0 and slope < -script.MaxSlope.Value or speed < 0 and slope > script.MaxSlope.Value then
        speed = m.div(speed, 3)
    end
    local nextSpeed = speed + normal * 8
    if speed > 0 then
        return math.min(nextSpeed, script.MaxSpeed.Value * unit)
    end
    return math.max(nextSpeed, -script.MaxSpeed.Value * unit)
end

function m:advanceFreeSlide()
    local p = frog.Position
    local size = script.GridSize.Value
    if p.X < -size.X / 2 or p.X >= size.X / 2 or p.Z < -size.Z / 2 or p.Z >= size.Z / 2 then
        player:Die("Squished")
        return
    end
    local y, xs, zs = game:GridInfoAt(p.X, p.Z)
    if not y then
        self.freeSlide = nil
        self.cell = nil
        self.jump = { mode = "Freefall" }
        return
    end
    local n = Vector3.cross4096(xs, zs)
    local s = self.speed
    local vx = accelerate(s.X, xs.Y, n.X)
    local vz = accelerate(s.Z, zs.Y, n.Z)
    local vy = s.Y + 8 * unit
    frog:FaceSurface(self.step[self.dir] * 16, Vector3.normal4096(frog.AxisY * -1))
    local dir = abs(vx) > abs(vz) and (vx > 0 and 1 or 3) or (vz > 0 and 0 or 2)
    local turn = dir ~= self.dir
    self.dir = dir
    self.pos = self.pos + V(vx, vy, vz)
    if self.pos.Y > y * unit then
        self.pos = V(self.pos.X, y * unit, self.pos.Z)
        vy = 0
    end
    self.speed = V(vx, vy, vz)
    for _, cell in ipairs(game:StackAt(p.X, p.Z)) do
        if flag(cell, 1) then
            local dy = p.Y - cell.Height
            local free = flag(cell, 128)
            if
                flag(cell, 4096) and abs(dy) < script.DeathHeight.Value
                or flag(cell, 4)
                    and (free and dy > script.DeathHeight.Value or not free and abs(dy) < 128)
            then
                self.pos = self.previous
                player:Die("Squished")
                return
            end
            if flag(cell, 2048) then
                self.freeSlide = nil
                self:beginRoll(true)
                return
            end
            if dy < script.MaxRise.Value then
                self.cell = cell
                if not free then
                    self.freeSlide = nil
                    self.y = floor(self.pos.Y / unit)
                    self.oldY = self.y
                end
                if turn then
                    self:groundMatrix()
                end
                return
            elseif free then
                player:Die("Squished")
                return
            end
        end
    end
    self.freeSlide = nil
    self.y = floor(self.pos.Y / unit)
    self.oldY = self.y
end
