-- Build the stack in file order. Tile keys stay authored when the linked
-- surface moves, as they do in a MAP. Heights are derived at scene load.
local workspace, Vector3, rotation, vertices, faces = ...
local grid = {}
local points = {}
local function point(i)
    if not points[i] then
        local v = assert(vertices[i], "Missing collision vertex " .. tostring(i))
        points[i] = Vector3.new(unpack(v))
    end
    return points[i]
end
local function center(sum)
    return math.floor(sum / 1024) * 256 + 128
end
local function bind(square, stack)
    local corners
    if square.Surface then
        corners = assert(faces[square.Surface], "Missing collision face " .. square.Surface)
    else
        corners = { square.Vertex0, square.Vertex1, square.Vertex2, square.Vertex3 }
    end
    local a = point(corners[1])
    local b = point(corners[2])
    local c = point(corners[3])
    local d = point(corners[4] or corners[3])
    local offset = square.HeightOffset or 0
    square.CornerHeights = { a.Y + offset, b.Y + offset, c.Y + offset, d.Y + offset }
    square.Height = math.floor((a.Y + b.Y + c.Y + d.Y) / 4) + offset
    -- GRID.C GetGridSquareCentre snaps the mean of the *linked* corners
    -- to a tile, even when the surface has moved across a stack boundary.
    square.Center =
        Vector3.new(center(a.X + b.X + c.X + d.X), square.Height, center(a.Z + b.Z + c.Z + d.Z))
    square.SightHeight = math.min(a.Y, b.Y, c.Y) + offset
    square.Normal = rotation.surface(a, b, c, d)
    square.Average = stack.Average
    assert(
        square.Flags >= 0 and square.Flags <= 4294967295 and square.Flags == math.floor(square.Flags),
        "Invalid grid flags on " .. square.Name
    )
end
local function register(parent)
    for _, obj in ipairs(parent:GetChildren()) do
        if obj.ClassName == "GridStack" then
            local x = obj.TileX
            local z = obj.TileZ
            assert(x == math.floor(x) and z == math.floor(z), "Expected integer grid coordinates")
            grid[x] = grid[x] or {}
            assert(not grid[x][z], "Overlapping stacks at " .. x .. ", " .. z)
            local stack = {}
            for _, square in ipairs(obj:GetChildren()) do
                if square.ClassName == "GridSquare" then
                    bind(square, obj)
                    stack[#stack + 1] = square
                end
            end
            grid[x][z] = stack
        elseif obj.ClassName == "Folder" or obj.ClassName == "LevelGeometry" then
            register(obj)
        end
    end
end
register(workspace)
return grid
