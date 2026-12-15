-- MAPVIEW.C CreateMapViewList. The original view plane is independent
-- of the window resolution. Include the camera itself as a fifth point.
local player = game.Players.Player1
local groups = script.Parent
local V = Vector3.new
local normal = Vector3.normal4096
local floor = math.floor
local min = math.min
local max = math.max
local function div(a, b)
    local q = a / b
    return q < 0 and math.ceil(q) or floor(q)
end

-- MapViewDrawLine records the first and last group covered on each row.
local left = {}
local right = {}
local function edge(a, b)
    local w = groups.Width.Value
    local h = groups.Depth.Value
    local row = div(a.Z, h)
    local last = div(b.Z, h)
    local dx = b.X - a.X
    local dz = b.Z - a.Z
    local sign = dz > 0 and 1 or -1
    local boundary = (row + (sign > 0 and 1 or 0)) * h
    local col = div(a.X, w)
    local function span(x)
        local nextCol = div(x, w)
        local lo = col
        local hi = nextCol
        if dx < 0 then
            do
                local nextLo = hi
                local nextHi = lo
                lo = nextLo
                hi = nextHi
            end
        end
        left[row] = min(lo, left[row] or lo)
        right[row] = max(hi, right[row] or hi)
        col = nextCol
    end
    -- Skip off-map rows without iterating over a distant horizon.
    if row < 0 and sign > 0 then
        boundary = boundary - row * h
        row = 0
    end
    if row >= groups.Rows.Value and sign < 0 then
        row = groups.Rows.Value - 1
        boundary = row * h
    end
    while row >= 0 and row < groups.Rows.Value do
        if (last - row) * sign < 0 then
            return
        end
        if row == last or (boundary - b.Z) * sign >= 0 then
            span(b.X)
            return
        end
        if math.abs(dz) >= 16 then
            span(a.X + div(floor((boundary - a.Z) / 4) * floor(dx / 4), floor(dz / 16)))
        else
            span(floor((a.Z + b.Z) / 2))
        end
        row = row + sign
        boundary = boundary + sign * h
    end
end

local function project(view)
    local x = view.rightAxis
    local y = view.downAxis
    local z = view.forwardAxis
    local eye = view.renderEye or view.eye
    local lastY
    local function ray(i, j)
        local d = x * (i * script.HalfWidth.Value)
            + y * (j * script.HalfHeight.Value)
            + z * script.Perspective.Value
        local v = V(floor(d.X / 4096), floor(d.Y / 4096), floor(d.Z / 4096))
        lastY = max(0, v.Y)
        if v.Y <= 0 then
            return eye + normal(V(v.X, 0, v.Z)) * 4
        end
        local t = div(-eye.Y * 256, v.Y)
        return eye + V(floor(t * v.X / 256), 0, floor(t * v.Z / 256))
    end
    local p = { ray(-1, 1), ray(-1, -1), ray(1, -1), ray(1, 1), eye }
    local sum = p[1] + p[2] + p[3] + p[4]
    -- CreateMapViewList replaces only X and Z of the last ray with the
    -- projected average. Its Y survives the normalisation for the border.
    local center = V(floor(sum.X / 4), eye.Y + lastY, floor(sum.Z / 4))
    for i = 1, 4 do
        local v = normal(p[i] - center) * script.Border.Value
        p[i] = p[i] + V(floor(v.X / 4096), 0, floor(v.Z / 4096))
    end
    for i = 1, 5 do
        p[i] = p[i] - groups.Origin.Value
    end
    left = {}
    right = {}
    for i = 1, 5 do
        edge(p[i], p[i % 5 + 1])
    end
    edge(p[4], p[1])
    local remaining = script.MaxGroups.Value
    for row = 0, groups.Rows.Value - 1 do
        if left[row] then
            local first = max(0, left[row])
            local last = min(groups.Columns.Value - 1, right[row], first + remaining - 1)
            left[row] = first
            right[row] = last
            remaining = remaining - max(0, last - first + 1)
        end
    end
end

-- UpdateLiveEntities uses the groups built at the end of the last tick.
function player:MapViewGroup(p)
    local col =
        min(groups.Columns.Value - 1, max(0, div(p.X - groups.Origin.Value.X, groups.Width.Value)))
    local row = min(groups.Rows.Value - 1, max(0, div(p.Z - groups.Origin.Value.Z, groups.Depth.Value)))
    if left[row] and col >= left[row] and col <= right[row] then
        return row * groups.Columns.Value + col
    end
end
function player:InMapView(p)
    return self:MapViewGroup(p) ~= nil
end
game.PostSimulation:connect(function()
    if player.View and player.View.forwardAxis then
        project(player.View)
    end
end)
