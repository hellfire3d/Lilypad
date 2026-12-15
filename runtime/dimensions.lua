-- UI values are immutable. A cloned control may safely share its dimensions.
local Vector2 = {}
local UDim = {}
local UDim2 = {}
local values = setmetatable({}, { __mode = "k" })
local function valueType(name)
    local meta = { name = name }
    function meta.__index(self, key)
        return values[self][key] or meta[key]
    end
    function meta.__newindex()
        error(name .. " is read-only", 2)
    end
    local function create(fields)
        local value = setmetatable({}, meta)
        values[value] = fields
        return value
    end
    return meta, create
end

local function number(n)
    if n == nil then
        return 0
    end
    assert(type(n) == "number" and math.abs(n) < math.huge, "Expected a finite number")
    return n
end

local vector, makeVector = valueType("Vector2")
function Vector2.new(x, y)
    return makeVector({ X = number(x), Y = number(y) })
end
Vector2.zero = Vector2.new()
Vector2.one = Vector2.new(1, 1)
function vector.__add(a, b)
    return Vector2.new(a.X + b.X, a.Y + b.Y)
end
function vector.__sub(a, b)
    return Vector2.new(a.X - b.X, a.Y - b.Y)
end
function vector.__unm(a)
    return Vector2.new(-a.X, -a.Y)
end
function vector.__mul(a, b)
    if type(a) == "number" then
        return b * a
    end
    if type(b) == "number" then
        return Vector2.new(a.X * b, a.Y * b)
    end
    return Vector2.new(a.X * b.X, a.Y * b.Y)
end
function vector.__div(a, b)
    if type(b) == "number" then
        return Vector2.new(a.X / b, a.Y / b)
    end
    return Vector2.new(a.X / b.X, a.Y / b.Y)
end
function vector.__eq(a, b)
    return a.X == b.X and a.Y == b.Y
end
function vector:Lerp(goal, alpha)
    return self + (goal - self) * alpha
end

local dim, makeDim = valueType("UDim")
function UDim.new(scale, offset)
    local n = number(offset)
    return makeDim({
        Scale = number(scale),
        Offset = n < 0 and math.ceil(n - 0.5) or math.floor(n + 0.5),
    })
end
function dim.__add(a, b)
    return UDim.new(a.Scale + b.Scale, a.Offset + b.Offset)
end
function dim.__sub(a, b)
    return UDim.new(a.Scale - b.Scale, a.Offset - b.Offset)
end
function dim.__eq(a, b)
    return a.Scale == b.Scale and a.Offset == b.Offset
end

local pair, makePair = valueType("UDim2")
function UDim2.new(x, y, yScale, yOffset)
    if getmetatable(x) == dim then
        assert(getmetatable(y) == dim and yScale == nil and yOffset == nil, "Expected two UDims")
    else
        x = UDim.new(x, y)
        y = UDim.new(yScale, yOffset)
    end
    return makePair({ X = x, Y = y, Width = x, Height = y })
end
function UDim2.fromScale(x, y)
    return UDim2.new(x, 0, y, 0)
end
function UDim2.fromOffset(x, y)
    return UDim2.new(0, x, 0, y)
end
function pair.__add(a, b)
    return UDim2.new(a.X + b.X, a.Y + b.Y)
end
function pair.__sub(a, b)
    return UDim2.new(a.X - b.X, a.Y - b.Y)
end
function pair.__eq(a, b)
    return a.X == b.X and a.Y == b.Y
end
function pair:Lerp(goal, alpha)
    local function blend(a, b)
        return UDim.new(a.Scale + (b.Scale - a.Scale) * alpha, a.Offset + (b.Offset - a.Offset) * alpha)
    end
    return UDim2.new(blend(self.X, goal.X), blend(self.Y, goal.Y))
end

local function kind(value)
    if values[value] then
        return getmetatable(value).name
    end
    return type(value)
end
return { Vector2 = Vector2, UDim = UDim, UDim2 = UDim2, typeof = kind }
