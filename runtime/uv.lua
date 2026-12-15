-- One clock per mesh or MAP_ANIM. All linked materials sample that
-- clock using the individual frame lengths in their own .anim files.
local lookup, meshes, sprites, Vector3 = ...
local offsets = {}
local clocks = {}
local function imageTick(item, start, steps)
    local t = start + steps * item.ImageStep
    if not (math.abs(t) < math.huge) then
        error(item.Name .. " needs finite ImageTick and ImageStep")
    end
    return t
end
local function initialize(item)
    if item.ImageTick == nil then
        item.ImageTick = 0
    end
    if item.ImageStep == nil then
        item.ImageStep = 1
    end
    imageTick(item, item.ImageTick, 0)
    return {}
end
local function advanceImage(item, clock)
    -- Rebase on script edits. Multiplying from the last seek keeps
    -- fractional speeds at the same frame boundaries as Studio preview.
    if clock.last ~= item.ImageTick or clock.rate ~= item.ImageStep then
        clock.start = item.ImageTick
        clock.rate = item.ImageStep
        clock.steps = 0
    end
    clock.steps = clock.steps + 1
    clock.last = imageTick(item, clock.start, clock.steps)
    item.ImageTick = clock.last
end
local meshClocks = {}
for i, item in ipairs(meshes) do
    meshClocks[i] = initialize(item)
    if item.DoubleSided == nil then
        item.DoubleSided = false
    end
    if item.ReceiveShadows == nil then
        item.ReceiveShadows = true
    end
end
-- Runtime sprites can disappear or rejoin the visible list at any index.
local spriteClocks = setmetatable({}, { __mode = "k" })
local function initializeSprite(item)
    item.Image = item.Image or ""
    item.Position = item.Position or Vector3.new(0, 0, 0)
    item.Scale = item.Scale or 1
    item.WorldSize = item.WorldSize or false
    item.Visible = item.Visible ~= false
    item.Kind = item.Kind or ""
    item.Tongueable = item.Tongueable or false
    -- Old scenes used -1 for the level clock and a nonnegative tick to hold a frame.
    if item.ImageStep == nil then
        if (item.ImageTick or -1) < 0 then
            item.ImageTick = 0
            item.ImageStep = 1
        else
            item.ImageStep = 0
        end
    end
    item.ImageTint = item.ImageTint or Vector3.new(128, 128, 128)
    item.Tint = item.Tint or Vector3.new(128, 128, 128)
    item.GlowScale = item.GlowScale or 1
    item.BlendMode = item.BlendMode or "Opaque"
    item.GlowBlendMode = item.GlowBlendMode or "Add"
    item.Glow = item.Glow or ""
    spriteClocks[item] = initialize(item)
end
for _, item in ipairs(sprites) do
    initializeSprite(item)
end
local function advanceSprites()
    for _, item in ipairs(sprites) do
        if item.Parent and item.ImageStep ~= 0 then
            advanceImage(item, spriteClocks[item])
        end
    end
end
local function advanceMeshes()
    for i, item in ipairs(meshes) do
        if item.Parent and item.ImageStep ~= 0 then
            advanceImage(item, meshClocks[i])
        end
    end
end
local function integer(item, key, lo, hi)
    local v = item[key]
    assert(
        type(v) == "number" and v == math.floor(v) and v >= lo and v <= hi,
        item.Name .. " needs an integer " .. key .. " between " .. lo .. " and " .. hi
    )
end
local function validate(item)
    integer(item, "Duration", 1, 65535)
    integer(item, "Tick", 0, item.Duration - 1)
    integer(item, "DeltaU", -128, 127)
    integer(item, "DeltaV", -128, 127)
    integer(item, "OffsetU", -255, 255)
    integer(item, "OffsetV", -255, 255)
end
for id, item in pairs(lookup) do
    if item.ClassName == "UVAnimation" then
        validate(item)
        clocks[id] = initialize(item)
        offsets[id] = item
    end
end

local function wrap(value)
    -- Keep negative movement relative to the PNG origin, not a VRAM page.
    return value < 0 and -(-value % 256) or value % 256
end
-- Evaluate from the authored state for Studio, or one tick from the
-- script's current state in play mode. Reset on the duration tick itself.
local function sample(item, steps)
    if not item.Enabled or steps == 0 then
        return item.Tick, item.OffsetU, item.OffsetV
    end
    local tick = item.Tick + steps
    local u = item.OffsetU
    local v = item.OffsetV
    if tick >= item.Duration then
        if steps == 1 then
            return 0, 0, 0
        end
        tick = tick % item.Duration
        steps = tick
        u = 0
        v = 0
    end
    return tick, wrap(u + steps * item.DeltaU), wrap(v + steps * item.DeltaV)
end
local function advance()
    for id, item in pairs(offsets) do
        if not item.Parent then
            offsets[id] = nil
            clocks[id] = nil
        elseif item.Enabled then
            local Tick, OffsetU, OffsetV = sample(item, 1)
            item.Tick = Tick
            item.OffsetU = OffsetU
            item.OffsetV = OffsetV
            advanceImage(item, clocks[id])
        end
    end
end
local function preview(steps)
    local result = {}
    for id, item in pairs(offsets) do
        local _, u, v = sample(item, steps)
        result[id] = {
            OffsetU = u,
            OffsetV = v,
            ImageTick = imageTick(item, item.ImageTick, item.Enabled and steps or 0),
        }
    end
    return result
end
return offsets, advance, preview, advanceMeshes, advanceSprites, advanceImage, initializeSprite
