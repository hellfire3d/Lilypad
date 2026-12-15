-- TestFrogHasLineOfSight and GRID.C's tile iterator.
local player = game.Players.Player1
local floor = math.floor
local V = Vector3.new
local function div(a, b)
    local n = a / b
    return n < 0 and math.ceil(n) or floor(n)
end
local function tile(n)
    return floor(n / 256)
end
local function visible(x, z, y)
    local stack = game:StackAt(x * 256, z * 256)
    if stack then
        for _, cell in ipairs(stack) do
            if y - script.Allowance.Value > cell.SightHeight then
                return false
            end
        end
    end
    return true
end
local function crosses(p, dx, dz, x, z)
    local function border(origin, other, u, v, lo, base)
        if u == 0 then
            return false
        end
        local k = div((lo - origin) * 4096, u)
        local hit = other + floor(v * k / 4096)
        return hit >= base and hit <= base + 256
    end
    local l = x * 256
    local b = z * 256
    return border(p.X, p.Z, dx, dz, l, b)
        or border(p.X, p.Z, dx, dz, l + 256, b)
        or border(p.Z, p.X, dz, dx, b, l)
        or border(p.Z, p.X, dz, dx, b + 256, l)
end

function player:CanSee(target)
    local p = self.Character.Position
    local delta = target - p
    local steps = math.max(1, floor(Vector3.lengthInt(delta) / 256))
    local x = tile(p.X)
    local z = tile(p.Z)
    if not visible(x, z, p.Y) then
        return false
    end
    if steps <= 1 then
        return true
    end
    local direction = Vector3.normal4096(delta)
    local step = V(floor(direction.X / 16), floor(direction.Y / 16), floor(direction.Z / 16))
    local horizontal = Vector3.normal4096(V(direction.X, 0, direction.Z))
    local nx = horizontal.X
    local nz = horizontal.Z
    local tx = tile(target.X)
    local tz = tile(target.Z)
    local i = 0
    while true do
        local a = x
        local b = z
        local last = i >= steps
        if last then
            x = tx
            z = tz
        else
            p = p + step
            x = tile(p.X)
            z = tile(p.Z)
        end
        local between = true
        if x == a and math.abs(z - b) > 1 then
            z = floor((z + b) / 2)
        elseif z == b and math.abs(x - a) > 1 then
            x = floor((x + a) / 2)
        elseif x ~= a and z ~= b and crosses(p, nx, nz, x, b) then
            p = p - step
            z = b
        elseif x ~= a and z ~= b and crosses(p, nx, nz, a, z) then
            p = p - step
            x = a
        else
            between = false
            i = i + 1
        end
        if (x ~= a or z ~= b or i >= steps) and not visible(x, z, p.Y) then
            return false
        end
        if not between and i >= steps and x == tx and z == tz then
            return true
        end
    end
end
