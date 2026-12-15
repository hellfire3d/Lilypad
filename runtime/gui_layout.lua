-- Resolve all GUI rectangles in drawable pixels, including button bounds.
local camera, dimensions, Vector3, width, height = ...
local V = dimensions.Vector2.new
local zero = dimensions.Vector2.zero
local viewport
local function resize(w, h)
    viewport = V(w, h)
    camera.ViewportSize = viewport
end
resize(width, height)

local function screenScale(screen)
    local ref = screen.ReferenceSize
    if not ref or ref == zero then
        return 1
    end
    assert(dimensions.typeof(ref) == "Vector2" and ref.X > 0 and ref.Y > 0,
        "ReferenceSize needs two positive dimensions or 0, 0")
    return math.min(viewport.X / ref.X, viewport.Y / ref.Y)
end

local function resolve(value, size, scale)
    if dimensions.typeof(value) == "UDim2" then
        return V(size.X * value.X.Scale + value.X.Offset * scale,
                 size.Y * value.Y.Scale + value.Y.Offset * scale)
    end
    -- Existing levels store Vector3 offsets in the original NTSC canvas.
    assert(value and value.Z, "Expected UDim2 for GUI Position and Size")
    return V(value.X, value.Y) * (viewport.Y / 240)
end

local function rectangle(obj, parent)
    if obj.ClassName == "ScreenGui" then
        return { AbsolutePosition = zero, AbsoluteSize = viewport, PixelScale = screenScale(obj) }
    end
    if obj.ClassName == "Frame" and obj.FillViewport then
        return { AbsolutePosition = zero, AbsoluteSize = viewport, PixelScale = parent.PixelScale }
    end
    local scale = parent.PixelScale
    local size = resolve(obj.Size, parent.AbsoluteSize, scale)
    local point = parent.AbsolutePosition + resolve(obj.Position, parent.AbsoluteSize, scale)
    if obj.Position.Z and obj.Parent.ClassName == "ScreenGui" then
        point = point + V(viewport.X / 2 - 184 * viewport.Y / 240, 0)
    end
    if obj.Size.Z then
        scale = viewport.Y / 240
    end
    local anchor = obj.AnchorPoint
    assert(dimensions.typeof(anchor) == "Vector2", "Expected Vector2 for AnchorPoint")
    return { AbsolutePosition = point - size * anchor, AbsoluteSize = size, PixelScale = scale }
end

-- A script can read the new bounds immediately after editing a parent, even
-- on a hidden screen. Rendering uses the same calculation in one tree walk.
local function bounds(obj)
    if obj.ClassName == "ScreenGui" then
        return rectangle(obj)
    end
    return rectangle(obj, bounds(obj.Parent))
end
local function attach(obj)
    local base = getmetatable(obj)
    local function read(self, key)
        if key == "AbsolutePosition" or key == "AbsoluteSize" or key == "PixelScale" then
            return bounds(self)[key]
        end
        if key == "Absolute" then
            local p = bounds(self).AbsolutePosition
            return Vector3.new(184 + (p.X - viewport.X / 2) * 240 / viewport.Y, p.Y * 240 / viewport.Y, 0)
        end
        return base.__index(self, key)
    end
    local function write(self, key, value)
        if key == "AbsolutePosition" or key == "AbsoluteSize" or key == "PixelScale" then
            error(key .. " is read-only", 2)
        end
        rawset(self, key, value)
    end
    setmetatable(obj, { __index = read, __newindex = write })
    if obj.ClassName == "ScreenGui" then
        obj.ReferenceSize = obj.ReferenceSize or zero
    else
        obj.AnchorPoint = obj.AnchorPoint or zero
    end
    bounds(obj)
end

return rectangle, attach, resize
