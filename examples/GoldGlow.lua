-- PARTICLE.C Gold_frog_glow_disp uses the owner's translated origin.
local frog = script.Parent
local template = script.Template.Value
local camera = workspace.Camera
local floor = math.floor
local glow = template:Clone(template.Parent)
local size = template.Size
local angle = 0
game.PostSimulation:connect(function()
    glow.Visible = false
    if not frog.Parent or not frog.Visible then
        angle = 0
        return
    end
    angle = (angle + script.PulseStep.Value) % 4096
    local viewport = camera.ViewportSize
    local p = camera:WorldToViewportPoint(frog.Position)
    if not p or math.abs(p.Y) >= 768 * viewport.Y / 240 then
        return
    end
    local depth = floor(p.Z / 2) + script.DepthOffset.Value
    if depth <= 0 or depth >= 4096 then
        return
    end
    local pulse = floor(math.sin(angle * math.pi / 2048) * 4096 + 0.5)
    local scale = (pulse + 14336) * 8 / depth / 256
    local width = floor(size.X.Offset * scale) * 2 * viewport.Y / 240
    local height = floor(size.Y.Offset * scale) * 2 * viewport.Y / 240
    glow.Position = UDim2.fromScale(p.X / viewport.X, p.Y / viewport.Y)
    glow.Size = UDim2.fromScale(width / viewport.X, height / viewport.Y)
    glow.Visible = true
end)
