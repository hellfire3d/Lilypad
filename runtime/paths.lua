-- Segment math follows PATH.C and MR_SPLIN.C. All distances use map units.
local Vector3, data, workspace, rotation, grid, game = ...
local floor = math.floor
local sin = math.sin
local cos = math.cos
local function trunc(n)
    return n < 0 and math.ceil(n) or floor(n)
end
local V = Vector3.new
local function normal(x, y, z)
    local n = Vector3.normal4096(V(x, y, z))
    return n.X, n.Y, n.Z
end

-- The original evaluator shifts after each product. In particular the
-- derivative uses (3*t*t)>>3, not three times the rounded square.
local function parameter(s, distance)
    local i = 3
    local e = distance * 32
    while i > 0 and e < floor(s["Threshold" .. i] / 8) do
        i = i - 1
    end
    if i > 0 then
        e = e - floor(s["Threshold" .. i] / 8)
    end
    local smooth = s["Smoothing" .. (i + 1)]
    local function term(t, c)
        return floor((t + floor(c / 2048)) * e / 8192)
    end
    return floor(term(term(term(0, smooth.X), smooth.Y), smooth.Z) / 32) + 512 * i
end
local function spline(s, t)
    local t2 = floor(t * t / 8)
    local t3 = floor(t2 * t / 2048)
    local a = s.Cubic
    local b = s.Quadratic
    local c = s.Linear
    local k = s.Constant
    local function point(j)
        return floor(t3 * a[j] / 65536) + floor(t2 * b[j] / 65536) + floor(t * c[j] / 256) + k[j] * 8
    end
    local function tangent(j)
        return floor(
            (floor(floor(3 * t * t / 8) * a[j] / 65536) + floor(t * b[j] / 128) + c[j] * 8) / 16
        )
    end
    return V(point("X"), point("Y"), point("Z")), V(normal(tangent("X"), tangent("Y"), tangent("Z")))
end

local function arc(s, d)
    local v = s.Start - s.Center
    local n = s.Normal
    local r = s.Radius
    local x, y, z = normal(v.X, v.Y, v.Z)
    local function cross(a, b, c, e)
        return -floor((a * b - c * e) / 4096)
    end
    local u = cross(y, n.Z, z, n.Y)
    local w = cross(z, n.X, x, n.Z)
    local h = cross(x, n.Y, y, n.X)
    local circumference = r * 0x6487
    local turns = trunc(d * 4096 / circumference)
    local angle = trunc((d * 262144 - turns * circumference) / (r * 0x192)) * math.pi / 2048
    local c = floor(cos(angle) * 4096 + 0.5)
    local b = floor(sin(angle) * 4096 + 0.5)
    local px = floor(c * r / 4096)
    local py = trunc(-s.Pitch * d / s.Length)
    local pz = floor(b * r / 4096)
    local function axis(i, j, k)
        return floor((i * px - j * py + k * pz) / 4096)
    end
    return s.Center + V(axis(x, n.X, u), axis(y, n.Y, w), axis(z, n.Z, h)),
        V(floor((u * c - x * b) / 4096), floor((w * c - y * b) / 4096), floor((h * c - z * b) / 4096))
end

-- MRCalculateSplineBezierMatrix shifts each control point before
-- multiplying by three. Authored curves share the particle spline math.
local function coefficients(a, b, c, d)
    local function scaled(v)
        return V(floor(v.X / 8), floor(v.Y / 8), floor(v.Z / 8))
    end
    a = scaled(a)
    b = scaled(b) * 3
    c = scaled(c) * 3
    d = scaled(d)
    return { Cubic = d - c + b - a, Quadratic = a * 3 - b * 2 + c, Linear = b - a * 3, Constant = a }
end
local function curve(s, t)
    if not s.Control1 then
        return spline(s, t)
    end
    -- Use local coordinates with three fractional bits on new control
    -- points. MR_SPLINE_WORLD_SHIFT then preserves whole-unit joins even
    -- when the adjoining segment ends off the original eight-unit grid.
    local origin = s.Start
    local matrix = coefficients(
        V(0, 0, 0),
        (s.Control1 - origin) * 8,
        (s.Control2 - origin) * 8,
        (s.End - origin) * 8
    )
    local p, tangent = spline(matrix, t)
    return origin + V(floor(p.X / 8), floor(p.Y / 8), floor(p.Z / 8)), tangent
end
local function position(s, d)
    if s.Control1 then
        return curve(s, floor(d * 2048 / s.Length))
    end
    if s.ClassName == "SplineSegment" then
        return spline(s, parameter(s, d))
    end
    if s.ClassName == "ArcSegment" then
        return arc(s, d)
    end
    local v = s.End - s.Start
    local function coord(c)
        return trunc(c * d / s.Length)
    end
    return s.Start + V(coord(v.X), coord(v.Y), coord(v.Z)), V(normal(v.X, v.Y, v.Z))
end

-- Older scenes put numbered segments in [world].
local function legacy(kind, length, f)
    local function vector(j)
        return V(f[j], f[j + 1], f[j + 2])
    end
    if kind == 2 then
        return { ClassName = "LineSegment", Length = length, Start = vector(4), End = vector(7) }
    end
    if kind == 1 then
        return {
            ClassName = "ArcSegment",
            Length = length,
            Start = vector(4),
            Center = vector(7),
            Normal = V(0, f[10], 0),
            Radius = f[11],
            Pitch = 0,
        }
    end
    local s = {
        ClassName = "SplineSegment",
        Length = length,
        Cubic = vector(4),
        Quadratic = vector(7),
        Linear = vector(10),
        Constant = vector(13),
    }
    for i = 1, 4 do
        s["Threshold" .. i] = f[15 + i]
        s["Smoothing" .. i] = vector(17 + 3 * i)
    end
    return s
end

local paths = {}
for _, obj in ipairs(workspace:GetDescendants()) do
    if obj.ClassName == "Path" then
        local path = {}
        for _, s in ipairs(obj:GetChildren()) do
            if
                s.ClassName == "SplineSegment"
                or s.ClassName == "ArcSegment"
                or s.ClassName == "LineSegment"
            then
                assert(
                    s.Length > 0 and s.Length == floor(s.Length),
                    "Invalid segment length on " .. obj.Name
                )
                if s.ClassName == "ArcSegment" then
                    assert(s.Radius > 0, "Invalid radius on " .. obj.Name)
                end
                path[#path + 1] = s
            end
        end
        paths[obj] = path
    end
end
for line in data:gmatch("[^\r\n]+") do
    local tag, values = line:match("^(%w+) (.+)$")
    local fields = {}
    for n in values:gmatch("%-?%d+") do
        fields[#fields + 1] = tonumber(n)
    end
    if tag == "segment" then
        local id, kind, length = unpack(fields, 1, 3)
        assert(length > 0 and kind >= 0 and kind <= 2, "Invalid path segment")
        local path = paths[id] or {}
        local s = legacy(kind, length, fields)
        path[#path + 1] = s
        paths[id] = path
    elseif tag == "cell" then
        local x, z, height, flags, average, sight = unpack(fields)
        grid[x] = grid[x] or {}
        local stack = grid[x][z] or {}
        stack[#stack + 1] = { Height = height, Flags = flags, Average = average, SightHeight = sight
            or height }
        grid[x][z] = stack
    else
        error("Unknown world record")
    end
end

-- ENTSTRCreateMovingMOF uses the raw runner. ENTSTRUpdateMovingMOF
-- projects it onto the land, even when a dog is waiting at a fixed point.
local function place(item, project)
    item.Position = item.PathPosition
    if item.AlignToPath == false then
        return
    end
    local tangent = item.PathTangent
    if project and item.ProjectOnLand then
        local x = item.Position.X
        local z = item.Position.Z
        local y, xs, zs = game:GridInfoAt(x, z)
        if y then
            item.Position = V(x, y, z)
            tangent = rotation.project(tangent, xs, zs)
        end
    end
    rotation.follow(item, tangent)
end

local function follow(item, moving, path)
    path = path or assert(paths[item.Path], "Invalid path on " .. item.Name)
    local i = item.Segment + 1
    local d = item.Distance
    local s = assert(path[i], "Invalid segment")
    if moving then
        item.AtEnd = false
        d = d + (item.Backwards and -item.Speed or item.Speed)
    end
    assert(math.abs(d) < 1000000, "Invalid path distance")
    -- PATH.C UpdatePathRunner. At exactly the far endpoint the runner
    -- turns immediately. At the start it turns on the first negative step.
    while d < 0 or d >= s.Length do
        local reverse = d < 0
        local edge = reverse and "Start" or "End"
        local nextIndex = i + (reverse and -1 or 1)
        if not path[nextIndex] then
            if item.OneShot then
                d = reverse and 0 or s.Length
                item.AtEnd = true
                item.RunnerActive = false
                item.PathEvent = "Hit" .. edge
                break
            elseif item.Repeat then
                nextIndex = reverse and #path or 1
                item.PathEvent = "Repeated" .. edge
                item.Cut = item.Cut + 1
            else
                item.Backwards = not reverse
                item.Turned = true
                item.PathEvent = "Bounced" .. edge
                d = reverse and -d or 2 * s.Length - d
                if d >= 0 and d <= s.Length then
                    break
                end
                nextIndex = i
            end
        end
        if nextIndex ~= i or item.Repeat then
            d = reverse and d + path[nextIndex].Length or d - s.Length
        end
        i = nextIndex
        s = path[i]
    end
    item.Segment = i - 1
    item.Distance = d
    local p, tangent = position(s, d)
    item.PathPosition = item.PathOffset and p + item.PathOffset or p
    item.PathTangent = item.Backwards and tangent * -1 or tangent
    place(item, true)
end
-- mapdebug.c MapDebugDisplayPath. Spline previews step the parameter
-- directly. Arc previews step the distance along the segment.
local function preview(s)
    local points = {}
    if s.ClassName == "SplineSegment" then
        for i = 0, 8 do
            points[i + 1] = curve(s, i * 256)
        end
    elseif s.ClassName == "ArcSegment" then
        points[1] = s.Start
        for i = 1, 16 do
            points[i + 1] = arc(s, floor(s.Length * i / 16))
        end
    elseif s.ClassName == "LineSegment" then
        local d = s.End - s.Start
        local delta = V(floor(d.X / 8), floor(d.Y / 8), floor(d.Z / 8))
        for i = 0, 8 do
            points[i + 1] = s.Start + delta * i
        end
        points[9] = s.End
    end
    return points
end
-- MRCalculateSplineBezierMatrix shifts the control points before
-- calculating the coefficients. Reuse the same spline sampler as paths.
local function bezier(a, b, c, d, up)
    local s = coefficients(a, b, c, d)
    return function(t)
        local p, tangent = spline(s, t)
        if up then
            return p, Vector3.normal4096(Vector3.cross4096(up, tangent))
        end
        local nx, _, nz = normal(tangent.Z, 0, -tangent.X)
        return p, V(nx, 0, nz)
    end
end
return follow, preview, bezier, place, paths
