-- PATH.C, ENTITY.C and GRID.C use column vectors with 12 fractional bits.
local Vector3 = ...
local V = Vector3.new
local floor = math.floor
local function trunc(x)
    return x < 0 and math.ceil(x) or floor(x)
end
-- Psy-Q libgte msc01.o and msc02.o share a 64..255 mantissa.
-- Generate SQRT and inverse SQRT with the original integer truncation.
local sqrt = {}
local inverse = {}
for i = 64, 255 do
    sqrt[i] = floor(512 * math.sqrt(i))
    inverse[i] = floor(32768 / math.sqrt(i))
end
local function magnitude(v)
    local n = v.X * v.X + v.Y * v.Y + v.Z * v.Z
    if n == 0 then
        return nil
    end
    local _, exponent = math.frexp(n)
    local scale = 2 ^ floor((exponent - 1) / 2)
    return floor(n * 64 / (scale * scale)), scale
end
function Vector3.lengthInt(v)
    local i, scale = magnitude(v)
    return i and floor(sqrt[i] * scale / 4096) or 0
end
local function normal(v)
    local i, scale = magnitude(v)
    if not i then
        return V(0, 0, 0)
    end
    local f = inverse[i] / scale
    return V(floor(v.X * f), floor(v.Y * f), floor(v.Z * f))
end
local function cross(a, b)
    return V(
        floor((a.Y * b.Z - a.Z * b.Y) / 4096),
        floor((a.Z * b.X - a.X * b.Z) / 4096),
        floor((a.X * b.Y - a.Y * b.X) / 4096)
    )
end
local function dot(a, b)
    return floor((a.X * b.X + a.Y * b.Y + a.Z * b.Z) / 4096)
end
local function angles(degrees)
    local a = math.rad(degrees)
    return floor(math.sin(a) * 4096 + 0.5), floor(math.cos(a) * 4096 + 0.5)
end

-- Psy-Q RotMatrix. The sum and difference angles avoid rounding two
-- intermediate products independently. Each returned column has scale 4096.
function Vector3.rotationAxes(angle)
    local function trig(n)
        return angles(n * 360 / 4096)
    end
    local sx, cx = trig(angle.X)
    local sy, cy = trig(angle.Y)
    local sz, cz = trig(angle.Z)
    local sp, cp = trig(angle.Z + angle.X)
    local sm, cm = trig(angle.Z - angle.X)
    local sc = trunc((sp + sm) / 2)
    local cs = trunc((sp - sm) / 2)
    local ss = trunc((cm - cp) / 2)
    local cc = trunc((cm + cp) / 2)
    local function mul(a, b)
        return floor(a * b / 4096)
    end
    return V(mul(cz, cy), sc + mul(cs, sy), ss - mul(cc, sy)),
        V(-mul(sz, cy), cc - mul(ss, sy), cs + mul(sc, sy)),
        V(sy, -mul(cy, sx), mul(cy, cx))
end
Vector3.normal4096 = normal
Vector3.cross4096 = cross
local function set(item, x, y, z)
    item.AxisX = x
    item.AxisY = y
    item.AxisZ = z
    item._yaw = item.Yaw
    item._pitch = item.Pitch
    item._roll = item.Roll
    item._basisX = rawget(item, "BasisX")
    item._basisY = rawget(item, "BasisY")
    item._basisZ = rawget(item, "BasisZ")
end
local function update(item)
    if
        item.Yaw == item._yaw
        and item.Pitch == item._pitch
        and item.Roll == item._roll
        and rawget(item, "BasisX") == rawget(item, "_basisX")
        and rawget(item, "BasisY") == rawget(item, "_basisY")
        and rawget(item, "BasisZ") == rawget(item, "_basisZ")
    then
        return
    end
    local s, c = angles(item.Yaw)
    local x = V(c, 0, -s)
    local y = V(0, 4096, 0)
    local z = V(s, 0, c)
    local function mix(a, b, i, j)
        local p = a * i + b * j
        return V(floor(p.X / 4096), floor(p.Y / 4096), floor(p.Z / 4096))
    end
    if item.Pitch ~= 0 then
        s, c = angles(item.Pitch)
        do
            local nextY = mix(y, z, c, s)
            local nextZ = mix(z, y, c, -s)
            y = nextY
            z = nextZ
        end
    end
    if item.Roll ~= 0 then
        s, c = angles(item.Roll)
        do
            local nextX = mix(x, y, c, s)
            local nextY = mix(y, x, c, -s)
            x = nextX
            y = nextY
        end
    end
    if rawget(item, "BasisX") or rawget(item, "BasisY") or rawget(item, "BasisZ") then
        assert(item.BasisX and item.BasisY and item.BasisZ, "A mesh basis needs all three columns")
        local function apply(v)
            local r = item.BasisX * v.X + item.BasisY * v.Y + item.BasisZ * v.Z
            return V(floor(r.X / 4096), floor(r.Y / 4096), floor(r.Z / 4096))
        end
        x = apply(x)
        y = apply(y)
        z = apply(z)
    end
    set(item, x, y, z)
end

local function world(item, v)
    update(item)
    local p = item.AxisX * v.X + item.AxisY * v.Y + item.AxisZ * v.Z
    return V(floor(p.X / 4096), floor(p.Y / 4096), floor(p.Z / 4096))
end
local function localVector(item, v)
    update(item)
    return V(dot(item.AxisX, v), dot(item.AxisY, v), dot(item.AxisZ, v))
end
local function orient(item, x, y, z)
    item.Yaw = math.deg(math.atan2(z.X, z.Z))
    item.Pitch = math.deg(math.atan2(-z.Y, math.sqrt(z.X * z.X + z.Z * z.Z)))
    item.Roll = math.deg(math.atan2(x.Y, y.Y))
    set(item, x, y, z)
end
-- ENTITY.C ENTSTRUpdateMovingMOF. Shift each slope dot product before
-- combining the two components. The projected tangent keeps its length.
local function project(tangent, xs, zs)
    local p = xs * dot(xs, tangent) + zs * dot(zs, tangent)
    return V(floor(p.X / 4096), floor(p.Y / 4096), floor(p.Z / 4096))
end
local function follow(item, z)
    local x
    if item.LocalAlign then
        x = math.abs(item.AxisX.Z) > 2048 and V(0, 0, 4096) or V(4096, 0, 0)
    else
        x = normal(V(z.Z, 0, -z.X))
    end
    orient(item, x, cross(z, x), z)
end
local function face(item, forward, up)
    local x = normal(cross(forward, up))
    orient(item, x, up * -1, cross(up, x))
end
local function bind(item)
    item.Yaw = item.Yaw or 0
    item.Pitch = item.Pitch or 0
    item.Roll = item.Roll or 0
    item.WorldVector = world
    item.LocalVector = localVector
    item.SetAxes = orient
    item.FaceSurface = face
    update(item)
end
-- GetGridSquareAverageNormal. A triangle repeats its last corner.
local function surface(a, b, c, d)
    local n = normal(cross((c - a) * 16, (b - a) * 16))
    if d.X == c.X and d.Y == c.Y and d.Z == c.Z then
        return n
    end
    local sum = n + normal(cross((b - d) * 16, (c - d) * 16))
    return normal(V(floor(sum.X / 2), floor(sum.Y / 2), floor(sum.Z / 2)))
end
return { bind = bind, update = update, follow = follow, surface = surface, project = project }
