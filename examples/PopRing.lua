-- PARTICLE.C Frog_pop_explosion_disp. The two octagons are projected
-- at SYSTEM_PERSPECTIVE relative to the owner's projected position.
local owner = script.Parent
local V = Vector3.new
local floor = math.floor
local corners = {
    { 0, -4096 },
    { 2896, -2896 },
    { 4096, 0 },
    { 2896, 2896 },
    { 0, 4096 },
    { -2896, 2896 },
    { -4096, 0 },
    { -2896, -2896 },
}
local life = 0
function owner:PopRing()
    life = script.Duration.Value
end
owner.Reset:connect(function()
    life = 0
end)
game.Died:connect(function(player)
    if player.Character == owner then
        owner:PopRing()
    end
end)

local function project(n)
    -- GTE first truncates the rotation result, then applies H / SZ.
    return floor(floor(n / 4096) * 87381 / 65536)
end
game.PostSimulation:connect(function()
    if life <= 0 or not owner.Parent then
        return
    end
    -- MRUpdateObjects decrements the generator before display.
    life = life - 1
    if life <= 0 then
        return
    end
    local a = ((game.PlayTicks or 0) * script.Spin.Value % 4096) * math.pi / 2048
    local radius = script.StartRadius.Value + (script.Duration.Value - life) * script.Growth.Value
    local c = floor(floor(math.cos(a) * 4096 + 0.5) * radius / 4096)
    local s = floor(floor(math.sin(a) * 4096 + 0.5) * radius / 4096)
    local outer = {}
    local inner = {}
    for i, p in ipairs(corners) do
        local x = p[1] * c - p[2] * s
        local y = p[1] * s + p[2] * c
        outer[i] = V(project(x), project(y), 0)
        inner[i] = V(project(x / 2), project(y / 2), 0)
    end
    local edge = script.OuterColor.Value * life
    local core = script.InnerColor.Value * life
    for i = 1, 8 do
        local j = i % 8 + 1
        game:DrawQuad({
            outer[i],
            outer[j],
            inner[i],
            inner[j],
            ScreenOrigin = owner.Position,
            Foreground = true,
            Blend = "Add",
            Color = edge,
            EndColor = core,
            Owner = script,
            Section = i,
        })
    end
end)
