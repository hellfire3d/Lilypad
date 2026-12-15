-- score.C CreateScoreSprite and UpdateScoreSprites.
local player = game.Players.Player1
local camera = workspace.Camera
local V = Vector3.new
local floor = math.floor
local active = {}

player.ScoreAwarded:connect(function(name, position)
    local template = script.Templates.Value:FindFirstChild(name)
    if not template then
        return
    end
    local p = camera:WorldToViewportPoint(position)
    if not p then
        return
    end
    local label = template:Clone(script.Target.Value)
    local size = camera.ViewportSize
    local origin = label.Position + UDim2.fromScale(p.X / size.X, p.Y / size.Y)
    label.Position = origin
    active[#active + 1] = { label = label, origin = origin, age = 0 }
end)

game.Tick:connect(function()
    for i = #active, 1, -1 do
        local entry = active[i]
        local label = entry.label
        entry.age = entry.age + 1
        local remaining = script.Lifetime.Value - entry.age
        if remaining <= 0 then
            label:Destroy()
            table.remove(active, i)
        else
            label.Position = entry.origin + UDim2.fromOffset(0, floor(-entry.age * script.RiseSpeed.Value))
            local level = entry.age * 32
            if entry.age >= 4 then
                label.BlendMode = "Add"
                label.Opacity = 1
                level = floor(128 * remaining / script.Lifetime.Value)
            end
            label.Color = V(level, level, level) * (255 / 128)
        end
    end
end)
