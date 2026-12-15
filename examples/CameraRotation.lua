-- MISC.C, COLLIDE.C and CAMERA.C. The two columns are the X and Z
-- axes of ca_mod_matrix. World Y stays vertical throughout.
local V = Vector3.new
local floor = math.floor
local abs = math.abs
local east = V(4096, 0, 0)
local north = V(0, 0, 4096)
local rotation = {}
script.Parent.Rotation = rotation

local normal = Vector3.normal4096

local function quadrant(v)
    if abs(v.Z) > abs(v.X) then
        return v.Z > 0 and 0 or 2
    end
    return v.X > 0 and 1 or 3
end

-- MRPointMatrixAtVector and the projected north controller direction.
function rotation:controls(direction, x, y, z)
    if not z then
        z = normal(direction)
        x = normal(V(z.Z, 0, -z.X))
        y = Vector3.cross4096(z, x)
    end
    local up = normal(V(y.X, 0, y.Z)) * -1
    return up, quadrant(up), x, y, z
end

local function project(item)
    local axis = item:WorldVector(north)
    local z = normal(V(axis.X, 0, axis.Z))
    return { x = normal(V(z.Z, 0, -z.X)), z = z }
end
local function transpose(a)
    return { x = V(a.x.X, 0, a.z.X), z = V(a.x.Z, 0, a.z.Z) }
end
local function apply(a, p)
    return V(floor((a.x.X * p.X + a.z.X * p.Z) / 4096), p.Y, floor((a.x.Z * p.X + a.z.Z * p.Z) / 4096))
end
local function mul(a, b)
    return { x = apply(a, b.x), z = apply(a, b.z) }
end
local function turn(angle)
    local z = game:RotateY(north, angle * 90 / 1024)
    return { x = V(z.Z, 0, -z.X), z = z }
end
local function world(a, item)
    if item then
        return mul(a, project(item))
    end
    return a
end

function rotation:reset()
    self.base = { x = east, z = north }
    self.snap = nil
end
function rotation:heading(item)
    return quadrant(world(self.base, item).z)
end

-- SetupCameraYRotation uses the dot product for the angle and the
-- cross product for its sign. MR_ACOS truncates positive entries.
function rotation:align()
    local z = self.base.z
    local root
    local dot
    local cross
    if z.Z > 0xb50 then
        root = 0
        dot = z.Z
        cross = z.X
    elseif z.Z < -0xb50 then
        root = 2048
        dot = -z.Z
        cross = -z.X
    elseif z.X > 0xb50 then
        root = 1024
        dot = z.X
        cross = -z.Z
    else
        root = 3072
        dot = -z.X
        cross = z.Z
    end
    if cross == 0 then
        self.snap = nil
        return
    end
    local theta = floor(math.acos(math.min(4096, math.max(-4096, dot)) / 4096) * 2048 / math.pi)
    self.snap = root
    self.angle = root + (cross > 0 and theta or -theta)
end
function rotation:transfer(previous, item)
    if previous ~= item then
        self.base = world(self.base, previous)
        if item then
            self.base = mul(self.base, transpose(project(item)))
        end
    end
    if item and not item.NoRotationSnapping then
        self:align()
    end
end

function rotation:offsets(item, twist, finished, source, target)
    if self.snap then
        local delta = self.snap - self.angle
        self.angle = self.angle + math.max(-32, math.min(32, delta))
        self.base = turn(self.angle)
        if self.angle == self.snap then
            self.snap = nil
        end
    end
    local a = self.base
    if twist ~= 0 then
        a = mul(turn(twist), a)
        if finished then
            self.base = a
        end
    end
    a = world(a, item)
    return apply(a, source), apply(a, target)
end
