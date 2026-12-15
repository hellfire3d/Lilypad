-- EFFECTS.C ResetTrail / UpdateEffects. Keep the most recent section
-- first. ResetTrail starts all pairs at the first post-movement pose.
local frog = script.Parent
local V = Vector3.new
local history = {}
local remaining = 0
local brightness = 0
game.Respawned:connect(function()
    remaining = 0
end)
game.Jumped:connect(function(player, high)
    if player.Character ~= frog then
        return
    end
    remaining = high and script.SuperTicks.Value or script.HopTicks.Value
    brightness = math.floor((script.StartBrightness.Value + script.MaxBrightness.Value) / 2)
    history = {}
end)

local function shade(value)
    local v = math.max(0, value)
    return V(v, v, v)
end

game.Tick:connect(function()
    if remaining <= 0 then
        return
    end
    remaining = remaining - 1
    if remaining <= script.FadeTicks.Value then
        brightness = math.max(0, brightness - script.FadeStep.Value)
    elseif brightness < script.MaxBrightness.Value then
        brightness = brightness + script.RiseStep.Value
    end
    local left = frog.Position + frog:WorldVector(script.Left.Value)
    local right = frog.Position + frog:WorldVector(script.Right.Value)
    table.insert(history, 1, { left, right })
    if #history > script.Sections.Value then
        table.remove(history)
    end
    if remaining == 0 or brightness == 0 then
        return
    end
    local color = shade(brightness)
    for i = 2, #history do
        local a = history[i - 1]
        local b = history[i]
        local nextColor = shade(brightness - (i - 1) * script.SectionFade.Value)
        game:DrawQuad({
            a[1],
            a[2],
            b[1],
            b[2],
            Color = color,
            EndColor = nextColor,
            Blend = "Add",
            Owner = script,
            Section = i,
        })
        color = nextColor
    end
end)
