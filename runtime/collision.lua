-- COLLIDE.C tests the owner radius, then animated contact points against
-- model primitives, then the actor origin against the rectangular form.
local game, meshes, signal, V, shapes = ...
local colliders = {}
local points = {}
local volumes = {}
local function formSquareAt(item, p)
    local o = item.BoundsOrigin
    local x = math.floor((p.X - o.X) / 256)
    local z = math.floor((p.Z - o.Z) / 256)
    for _, child in ipairs(item._children) do
        if child.ClassName == "FormSquare" and child.X == x and child.Z == z then
            return child
        end
    end
end

for _, item in ipairs(meshes) do
    item.Touched = signal()
    item.FormSquareAt = formSquareAt
    local tiles = {}
    for _, child in ipairs(item:GetChildren()) do
        if child.ClassName == "FormSquare" then
            local b = item.BoundsSize
            for _, k in ipairs({ "X", "Z" }) do
                local i = child[k]
                assert(
                    i >= 0 and i == math.floor(i) and i * 256 < b[k],
                    "Form square outside " .. item.Name
                )
            end
            local id = child.Z * math.ceil(b.X / 256) + child.X
            assert(not tiles[id], "Duplicate form square on " .. item.Name)
            tiles[id] = true
            assert(
                child.Flags >= 0 and child.Flags <= 65535 and child.Flags == math.floor(child.Flags),
                "Form square flags must be unsigned 16-bit integers"
            )
            local h = item.BoundsOrigin.Y + child.HeightOffset
            assert(h >= -32768 and h <= 32767 and h == math.floor(h), "Invalid form square height")
        elseif child.ClassName == "CollisionPoint" then
            assert(
                child.Vertex >= 0 and child.Vertex == math.floor(child.Vertex),
                "Expected a nonnegative vertex index"
            )
            points[item] = points[item] or {}
            table.insert(points[item], child)
        elseif shapes.types[child.ClassName] then
            shapes.validate(child)
            child.Touched = signal()
            volumes[item] = volumes[item] or {}
            table.insert(volumes[item], child)
        end
    end
    if volumes[item] or (item.BoundsOrigin and item.BoundsSize) then
        colliders[#colliders + 1] = item
    end
end

-- The PSX animation pass updates part-to-world transforms after UpdateFrogs.
-- Capture completed poses, never positions interpolated for presentation.
local function capture()
    for owner, list in pairs(volumes) do
        if owner.Parent then
            for _, shape in ipairs(list) do
                if shape.Parent then
                    shapes.capture(owner, shape)
                end
            end
        end
    end
    for owner, list in pairs(points) do
        if owner.Parent then
            for _, pt in ipairs(list) do
                if pt.Parent and pt.Enabled then
                    pt.WorldPosition = owner:GetVertexPosition(pt.Part, pt.Vertex)
                end
            end
        end
    end
end

local function contact(item, p, actor)
    if volumes[item] then
        local list = points[actor]
        for i = 1, list and #list or 1 do
            local pt = list and list[i]
            if not pt or (pt.Parent and pt.Enabled and pt.WorldPosition) then
                for _, box in ipairs(volumes[item]) do
                    if box.Parent and box.Enabled then
                        local v = shapes.inside(item, box, pt and pt.WorldPosition or p)
                        if v then
                            return v, box, pt
                        end
                    end
                end
            end
        end
    end
    local o = item.BoundsOrigin
    local b = item.BoundsSize
    if o and b then
        local v = item:LocalVector(p - item.Position) * (1 / item.Scale)
        if
            v.Y >= o.Y
            and v.Y <= o.Y + b.Y
            and v.X > o.X
            and v.X < o.X + b.X
            and v.Z > o.Z
            and v.Z < o.Z + b.Z
        then
            local square = item:FormSquareAt(v)
            if not square or square.Flags % 2 == 1 then
                return v, nil, nil, square
            end
        end
    end
end

-- MAPLOAD.C includes box dimensions and offsets when sizing the early
-- rejection sphere. Recheck them here because scripts can change either.
local function squared(v)
    return v.X * v.X + v.Y * v.Y + v.Z * v.Z
end
local function radius(item)
    local r = item.RadiusSquared
    if r and volumes[item] then
        for _, box in ipairs(volumes[item]) do
            -- MAPLOAD.C uses the global animation bounds for rigid parts.
            if box.Enabled and box.Parent and box.Part == "" then
                r = math.max(r, shapes.bound(box) + 100)
            end
        end
    end
    return r
end

function game:GetColliders()
    local items = {}
    for _, item in ipairs(colliders) do
        if item.Parent then
            items[#items + 1] = item
        end
    end
    return items
end

function game:Contact(item, p, actor)
    if not item.Parent or not item.Visible or item.Scale <= 0 then
        return
    end
    local r2 = radius(item)
    if not r2 or squared(p - item.Position) < r2 * item.Scale ^ 2 then
        return contact(item, p, actor)
    end
end

function game:FormAt(p, carrier, forbidden, acceptsGoal, actor)
    for _, item in ipairs(colliders) do
        local kind = item.Collision
        if
            item ~= carrier
            and item ~= forbidden
            and kind
            and kind ~= "None"
            and (kind ~= "Checkpoint" or acceptsGoal)
        then
            local v, box, pt, square = self:Contact(item, p, actor)
            if v then
                return item, v, box, pt, square
            end
        end
    end
end

-- MR_DEBUG.C MRDebugPlotCollPrim and MapDebugDisplayForm.
local function guide(node)
    if node.ClassName == "CollisionPoint" then
        return { node.Parent:GetVertexPosition(node.Part, node.Vertex) }
    end
    local lines = {}
    local function line(a, b)
        lines[#lines + 1] = a
        lines[#lines + 1] = b
    end
    if node.ClassName == "FormSquare" then
        local owner = node.Parent
        local o = owner.BoundsOrigin + V(node.X * 256, node.HeightOffset, node.Z * 256)
        local function corner(x, z)
            return owner.Position + owner:WorldVector((o + V(x, 0, z)) * owner.Scale)
        end
        local a = corner(0, 0)
        local b = corner(256, 0)
        local c = corner(256, 256)
        local d = corner(0, 256)
        line(a, b)
        line(b, c)
        line(c, d)
        line(d, a)
    elseif shapes.types[node.ClassName] then
        local owner = node.Parent
        local h = shapes.extents(node)
        local center, x, y, z, scale, u, v, w = shapes.frame(owner, node)
        lines.Center = center
        lines.AxisX = x
        lines.AxisY = y
        lines.AxisZ = z
        lines.ParentX = u
        lines.ParentY = v
        lines.ParentZ = w
        lines.Scale = scale
        local function corner(i, j, k)
            return center + (x * (h.X * i) + y * (h.Y * j) + z * (h.Z * k)) * (scale / 4096)
        end
        for a = -1, 1, 2 do
            for b = -1, 1, 2 do
                line(corner(-1, a, b), corner(1, a, b))
                line(corner(a, -1, b), corner(a, 1, b))
                line(corner(a, b, -1), corner(a, b, 1))
            end
        end
    elseif node.ClassName == "MeshEntity" and node.BoundsOrigin and node.BoundsSize then
        local o = node.BoundsOrigin
        local b = node.BoundsSize
        local function point(x, z)
            return node.Position + node:WorldVector((o + V(x, 0, z)) * node.Scale)
        end
        assert(b.X >= 0 and b.X <= 65536 and b.Z >= 0 and b.Z <= 65536, "Invalid form size")
        for z = 0, b.Z, 256 do
            line(point(0, z), point(b.X, z))
        end
        for x = 0, b.X, 256 do
            line(point(x, 0), point(x, b.Z))
        end
    else
        return
    end
    return lines
end
return capture, guide
