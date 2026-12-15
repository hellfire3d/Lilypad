-- COLLIDE.C ReactFrogWithForm and FROG.C UpdateFrogMatrix.
local player = game.Players.Player1
local frog = player.Character
local m = player.Motion
local V = Vector3.new
local floor = math.floor
local abs = math.abs
local forward = V(0, 0, 4096)
assert(script.CenterSpeed.Value > 0, "CenterSpeed must be positive")
local function quadrant(axis)
    if abs(axis.Z) > abs(axis.X) then
        return axis.Z > 0 and 0 or 2
    end
    return axis.X > 0 and 1 or 3
end
local function horizontal(v)
    return Vector3.normal4096(V(v.X, 0, v.Z))
end

-- ProjectMatrixOntoWorldXZ(frog matrix * transpose(platform matrix)).
-- The forward column of the transpose is the platform's third row.
function m:storeFacing(item)
    local row = V(item.AxisX.Z, item.AxisY.Z, item.AxisZ.Z)
    local z = horizontal(frog:WorldVector(row))
    self.relative = { x = Vector3.normal4096(V(z.Z, 0, -z.X)), z = z }
end

local function snap(item)
    local facing = frog:WorldVector(forward)
    if item.NoRotationSnapping then
        local z = horizontal(facing)
        local x = Vector3.normal4096(Vector3.cross4096(item.AxisY, z))
        frog:SetAxes(x, item.AxisY, z)
    else
        m.dir = quadrant(horizontal(item:LocalVector(facing)))
        local yaw = m.dir * 90
        frog:SetAxes(
            game:RotateY(item.AxisX, yaw),
            game:RotateY(item.AxisY, yaw),
            game:RotateY(item.AxisZ, yaw)
        )
    end
    m:storeFacing(item)
end

function m:detach()
    if not self.support then
        return
    end
    self.dir = quadrant(frog:WorldVector(forward))
    player.View:changeSupport(nil)
    self.support = nil
    self.relative = nil
end

function m:ride(landing)
    local item = self.support
    local p = item.Position + item:WorldVector(self.integer(self.offset)) * item.Scale
    self.pos = p * self.unit
    if not landing then
        local basis = self.relative
        frog:SetAxes(item:WorldVector(basis.x), item.AxisY, item:WorldVector(basis.z))
    end
    frog.Position = self.integer(self.pos)
end

function m:attach(item, point, square)
    square = square or item:FormSquareAt(point)
    local axis = item:WorldVector(forward)
    if axis.X ^ 2 + axis.Z ^ 2 < 0x700 ^ 2 then
        return
    end
    -- ReactFrogWithForm checks the incoming height before snapping to
    -- the form. Centring then takes over the stun counter, not the shake.
    self:impact(
        frog.Position.Y - self.oldY,
        item.SoftLanding or square and floor(square.Flags / 256) % 2 == 1
    )
    if player.State ~= "Playing" then
        return
    end
    self.stun = 0
    local o = item.BoundsOrigin
    local height = o.Y + (square and square.HeightOffset or 0)
    local x = self.center(point.X - o.X) + o.X
    local z = self.center(point.Z - o.Z) + o.Z
    -- Even with centering disabled, the ends of a form pull inward.
    local cx = not item.NoCenterX or abs(point.X) > (item.BoundsSize.X - 256) / 2
    local cz = not item.NoCenterZ or abs(point.Z) > (item.BoundsSize.Z - 256) / 2
    local dx = cx and x - point.X or 0
    local dz = cz and z - point.Z or 0
    self.centerGoal = V(point.X + dx, height, point.Z + dz)
    local n = floor(Vector3.lengthInt(V(dx, 0, dz)) / script.CenterSpeed.Value) + 1
    self.localCenter = V(x, height, z)
    self.offset = V(point.X, height, point.Z) * self.unit
    self.speed = V(self.div(dx * self.unit, n), 0, self.div(dz * self.unit, n))
    self.centerTicks = (cx or cz) and n or 0

    snap(item)
    if not item.NoEntityAngle then
        self.angle = quadrant(item:LocalVector(player.View.north))
    end
    player.View:changeSupport(item)
    self.support = item
    self.jump = nil
    self.cell = nil
    self.forbidden = nil
    self.roll = nil
    self.spring = nil
    self.targetY = height
    self.slide = nil
    self.freeSlide = nil
    if cx or cz then
        self:ride(true)
    end
    self.oldY = frog.Position.Y
    self.y = frog.Position.Y
    player.AnimationRequested:fire(
        (abs(dx) >= script.StruggleDistance.Value or abs(dz) >= script.StruggleDistance.Value)
                and "Struggle"
            or "Pant"
    )
    item.Landed:fire(player, square)
    game.Landed:fire(player, item, nil, square)
end

function m:centerOnPlatform()
    local centering = self.centerTicks > 0
    if centering then
        self.centerTicks = self.centerTicks - 1
        if self.centerTicks == 0 then
            self.offset = self.centerGoal * self.unit
            self.speed = V(0, 0, 0)
            player.AnimationRequested:fire("Pant")
        else
            self.offset = self.offset + self.speed
        end
    end
    self:ride()
    if not centering then
        self.y = frog.Position.Y
    end
end
