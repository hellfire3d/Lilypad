-- API.SRC/MR_COLL.C tests the point in the owner's local axes.
local Vector3 = ...
local V = Vector3.new
local floor = math.floor
local shapes = { types = { CollisionBox = true, CollisionSphere = true, CollisionCylinder = true } }
local function squared(v)
    return v.X * v.X + v.Y * v.Y + v.Z * v.Z
end

function shapes.validate(shape)
    shape.Part = shape.Part or ""
    shape.Reaction = shape.Reaction or "Inherit"
    assert(
        shape.Reaction == "Inherit"
            or shape.Reaction == "Deadly"
            or shape.Reaction == "Bounce"
            or shape.Reaction == "Form",
        "Expected collision reaction Inherit, Deadly, Bounce or Form"
    )
    if shape.ClassName ~= "CollisionSphere" then
        shape.Orientation = shape.Orientation or V(0, 0, 0)
        local a = shape.Orientation
        assert(type(a) == "table" and a.X and a.Y and a.Z, "Orientation needs three angles in degrees")
        if shape.BasisX or shape.BasisY or shape.BasisZ then
            local x = shape.BasisX
            local y = shape.BasisY
            local z = shape.BasisZ
            assert(x and y and z and x.X and y.Y and z.Z, "Expected three collision basis columns")
            for _, column in ipairs({ x, y, z }) do
                for _, value in ipairs({ column.X, column.Y, column.Z }) do
                    assert(
                        value == floor(value) and value >= -32768 and value <= 32767,
                        "Collision matrix entries must be signed 16-bit integers"
                    )
                end
            end
            local normal = Vector3.cross4096(x, y)
            assert(
                normal.X * z.X + normal.Y * z.Y + normal.Z * z.Z ~= 0,
                "Collision axes must span three dimensions"
            )
        end
    end
    if shape.ClassName == "CollisionBox" then
        local h = shape.HalfSize
        assert(h.X > 0 and h.Y > 0 and h.Z > 0, "Collision box needs positive half sizes")
    else
        assert(shape.RadiusSquared > 0, "Collision radius squared must be positive")
        if shape.ClassName == "CollisionCylinder" then
            assert(shape.HalfLength > 0, "Cylinder half length must be positive")
            assert(
                shape.Axis == "X" or shape.Axis == "Y" or shape.Axis == "Z",
                "Expected cylinder axis X, Y or Z"
            )
        end
    end
end

local function rotate(x, y, z, v)
    local r = x * v.X + y * v.Y + z * v.Z
    return V(floor(r.X / 4096), floor(r.Y / 4096), floor(r.Z / 4096))
end

-- MR_COLL.C multiplies the matrices before transposing. Projecting
-- twice would introduce a second rounding step at the contact boundary.
function shapes.capture(owner, shape)
    if shape.Part == "" then
        shape._pose = nil
        return
    end
    shape._pose = { owner:GetPartFrame(shape.Part) }
    shape._pose.part = shape.Part
end

function shapes.frame(owner, shape)
    local center
    local u
    local v
    local w
    local scale
    if shape.Part ~= "" then
        local origin
        local pose = shape._pose
        if pose and pose.part == shape.Part then
            origin, u, v, w, scale = unpack(pose)
        else
            origin, u, v, w, scale = owner:GetPartFrame(shape.Part)
        end
        center = origin + rotate(u, v, w, shape.Offset * scale)
    else
        center = owner.Position + owner:WorldVector(shape.Offset * owner.Scale)
        u = owner.AxisX
        v = owner.AxisY
        w = owner.AxisZ
        scale = owner.Scale
    end
    local a = shape.Orientation
    if
        shape.ClassName == "CollisionSphere"
        or (not shape.BasisX and a.X == 0 and a.Y == 0 and a.Z == 0)
    then
        return center, u, v, w, scale, u, v, w
    end
    local x = shape.BasisX
    local y = shape.BasisY
    local z = shape.BasisZ
    if a.X ~= 0 or a.Y ~= 0 or a.Z ~= 0 then
        local u, v, w = Vector3.rotationAxes(a * (4096 / 360))
        if x then
            do
                local nextX = rotate(x, y, z, u)
                local nextY = rotate(x, y, z, v)
                local nextZ = rotate(x, y, z, w)
                x = nextX
                y = nextY
                z = nextZ
            end
        else
            x = u
            y = v
            z = w
        end
    end
    return center, rotate(u, v, w, x), rotate(u, v, w, y), rotate(u, v, w, z), scale, u, v, w
end

local function dot(a, b)
    return floor((a.X * b.X + a.Y * b.Y + a.Z * b.Z) / 4096)
end
function shapes.inside(owner, shape, p)
    local center, x, y, z, scale = shapes.frame(owner, shape)
    if scale <= 0 then
        return
    end
    local d = p - center
    local v = V(dot(x, d), dot(y, d), dot(z, d)) * (1 / scale)
    if shape.ClassName == "CollisionBox" then
        local h = shape.HalfSize
        if math.abs(v.X) < h.X and math.abs(v.Y) < h.Y and math.abs(v.Z) < h.Z then
            return v
        end
    elseif shape.ClassName == "CollisionSphere" then
        if squared(v) < shape.RadiusSquared then
            return v
        end
    else
        local axial = v[shape.Axis]
        if math.abs(axial) < shape.HalfLength and squared(v) - axial * axial < shape.RadiusSquared then
            return v
        end
    end
end

-- MAPLOAD.C adds the squared offset to the shape's squared radius.
function shapes.bound(shape)
    local r = squared(shape.Offset)
    if shape.ClassName == "CollisionBox" then
        return r + squared(shape.HalfSize)
    end
    if shape.ClassName == "CollisionCylinder" then
        r = r + shape.HalfLength ^ 2
    end
    return r + shape.RadiusSquared
end

-- MRDebugPlotCollPrim draws the enclosing cuboid for all three kinds.
function shapes.extents(shape)
    if shape.ClassName == "CollisionBox" then
        return shape.HalfSize
    end
    local radius = math.sqrt(shape.RadiusSquared)
    local h = V(radius, radius, radius)
    if shape.ClassName == "CollisionCylinder" then
        h[shape.Axis] = shape.HalfLength
    end
    return h
end
return shapes
