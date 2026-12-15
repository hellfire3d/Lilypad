-- WATER.C WaterInitialiseSinOffsetsTable. Differences of consecutive
-- rsin(i*128) >> 9 samples, including the final return to zero.
local delta = {
    1,
    2,
    1,
    1,
    1,
    1,
    0,
    1,
    -1,
    0,
    -1,
    -1,
    -1,
    -1,
    -2,
    -1,
    -2,
    -2,
    -1,
    -1,
    -1,
    -1,
    0,
    0,
    0,
    0,
    1,
    1,
    1,
    1,
    2,
    2,
}
local mesh = script.Parent
local V = Vector3.new
local groups = {}
local seen = {}
for i = 1, #delta do
    groups[i] = {}
end

-- MapCreateWibbleWater visits FT4 before GT4. The sort was disabled,
-- so first occurrence in the polygon list determines a vertex's phase.
local surface = mesh:GetLayerVertices("Environment", "FT4")[1]
local height = script.AutoHeight.Value and surface and mesh:GetVertex(surface).Y
    or script.SurfaceHeight.Value
local count = 0
local hasBed = false
for _, kind in ipairs({ "FT4", "GT4" }) do
    local vertices = mesh:GetLayerVertices("Background", kind)
    if #vertices > 0 then
        hasBed = true
    end
    for _, index in ipairs(vertices) do
        if not seen[index] and mesh:GetVertex(index).Y > height + script.Tolerance.Value then
            seen[index] = true
            local group = groups[1 + count % #delta]
            group[#group + 1] = index
            count = count + 1
        end
    end
end
-- MapCreateWibbleWater returns early only for an empty candidate list.
-- A bed entirely above the cutoff still advances the session counter.
if not hasBed then
    return
end

-- WaterWibbleVertices increments the position on every tick, including
-- repeated table entries. Z uses the same table a quarter cycle ahead.
local x = {}
local z = {}
game.PostSimulation:connect(function()
    local clock = game.Session.WaterTicks or 0
    local phase = math.floor(clock / math.max(1, math.floor(script.StepTicks.Value)))
        + math.floor(script.Phase.Value)
    game.Session.WaterTicks = (clock + 1) % 65536
    if count == 0 then
        return
    end
    for i, group in ipairs(groups) do
        local k = phase + i - 1
        x[i] = (x[i] or 0) + delta[k % 32 + 1]
        z[i] = (z[i] or 0) + delta[(k + 8) % 32 + 1]
        local offset = V(x[i] * script.Strength.Value, 0, z[i] * script.Strength.Value)
        for _, index in ipairs(group) do
            mesh:SetVertexOffset(index, offset)
        end
    end
end)
