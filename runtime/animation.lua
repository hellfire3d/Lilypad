local meshes, V, signal, query = ...
local function animations(item)
    local names = query(item.Model)
    return names
end
local function partNames(item)
    local _, names = query(item.Model)
    return names
end

local function length(item, action)
    return query(item.Model, action or item.Animation or "")
end

-- MR_ANIM.C counts simulation ticks per virtual cel. An update period
-- of zero also advances on every update.
local function period(item)
    local n = item.AnimationPeriod
    if n == 1 then
        return 1
    end
    assert(
        type(n) == "number" and n >= 0 and n <= 65535 and n % 1 == 0,
        "AnimationPeriod must be a whole number from 0 to 65535"
    )
    return n == 0 and 1 or n
end

local function duration(item, action)
    return length(item, action) * period(item)
end

local function startTick(item, action, tick)
    if tick == nil or tick == 0 then
        return 0
    end
    assert(
        type(tick) == "number" and tick >= 0 and tick % 1 == 0 and tick < length(item, action),
        "AnimationTick must be a whole tick within the animation"
    )
    return tick
end

local function play(item, action, looped, tick)
    item.Animation = action
    item.AnimationTick = startTick(item, action, tick)
    item.AnimationPhase = 0
    item.Playing = true
    item.Looped = looped ~= false
end

local function faces(item, action, tick)
    local copy = query(item.Model, action or item.Animation or "", tick or item.AnimationTick)
    for _, face in ipairs(copy) do
        face.UV = {}
        face.Colors = {}
        for i, c in ipairs(face) do
            face[i] = V(c[1], c[2], c[3])
            face.Colors[i] = V(c[4], c[5], c[6])
            face.UV[i] = V(c[7], c[8], 0)
        end
    end
    return copy
end

-- MRAnimEnvUpdateModelLWTransforms combines the part and owner rotations
-- before applying a local vertex. Translation is shifted separately.
local function partScale(item, part)
    local scale = 1
    if item._parts then
        for _, node in ipairs(item._parts) do
            if node.Part == part then
                scale = node.Scale or 1
            end
        end
    end
    return scale
end
local function partFrame(item, part)
    local a, b, c, d, e, f, g, h, i, tx, ty, tz =
        query(item.Model, item.Animation or "", item.AnimationTick, part)
    return item.Position + item:WorldVector(V(tx, ty, tz) * item.Scale),
        item:WorldVector(V(a, d, g)),
        item:WorldVector(V(b, e, h)),
        item:WorldVector(V(c, f, i)),
        item.Scale * partScale(item, part)
end
local function vertexPosition(item, part, vertex)
    local x, y, z, a, b, c, d, e, f, g, h, i, tx, ty, tz =
        query(item.Model, item.Animation or "", item.AnimationTick, part, vertex, partScale(item, part))
    local colX = item:WorldVector(V(a, d, g) * item.Scale)
    local colY = item:WorldVector(V(b, e, h) * item.Scale)
    local colZ = item:WorldVector(V(c, f, i) * item.Scale)
    local p = colX * x + colY * y + colZ * z
    return item.Position
        + item:WorldVector(V(tx, ty, tz) * item.Scale)
        + V(math.floor(p.X / 4096), math.floor(p.Y / 4096), math.floor(p.Z / 4096))
end
for _, item in ipairs(meshes) do
    for _, child in ipairs(item._children) do
        if child.ClassName == "ModelParts" then
            item._parts = child._children
        end
    end
    item.AnimationTick = startTick(item, item.Animation, item.AnimationTick)
    if item.AnimationPeriod == nil then
        item.AnimationPeriod = 1
    end
    period(item)
    item.AnimationPhase = 0
    item.GetAnimationDuration = duration
    item.InterpolateAnimation = item.InterpolateAnimation or false
    item.GetFaces = faces
    item.GetAnimations = animations
    item.GetPartNames = partNames
    item.GetPartFrame = partFrame
    item.Looped = item.Looped ~= false
    item.Playing = item.Playing ~= false
    item.Play = play
    item.GetAnimationLength = length
    item.GetVertexPosition = vertexPosition
    item.AnimationEnded = signal()
end

return function(item)
    if not item.Playing then
        return
    end
    local phase = item.AnimationPhase + 1
    if phase < period(item) then
        item.AnimationPhase = phase
        return
    end
    item.AnimationPhase = 0
    local nextTick = item.AnimationTick + 1
    if not item.Looped then
        local count = length(item)
        if nextTick % count == 0 then
            item.AnimationTick = count - 1
            item.Playing = false
            item.AnimationEnded:fire(item.Animation)
            return
        end
    end
    item.AnimationTick = nextTick
end
