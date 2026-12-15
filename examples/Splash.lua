-- COLLIDE.C FrogSplashAnimList. The ring stays on the surface as the frog sinks.
local frog = script.Parent
local V = Vector3.new
local floor = math.floor
local origin
local age
local behind
game.Died:connect(function(player, reason, cause)
    if player.Character ~= frog or (cause ~= "Water" and cause ~= "DeepWater") then
        return
    end
    origin = frog.Position
    age = 0
    behind = frog.DrawBehind
    frog.DrawBehind = script.DrawBehind.Value
    script[cause]:Play()
end)
game.Respawned:connect(function()
    if origin then
        frog.DrawBehind = behind
    end
    origin = nil
    age = nil
end)
game.Tick:connect(function()
    if not age then
        return
    end
    local t = age - script.DelayTicks.Value
    age = age + 1
    if t < 0 then
        return
    end
    local frame = floor(t / math.max(1, script.FrameTicks.Value))
    if frame >= 9 then
        age = nil
        return
    end
    local tint = 128 - math.max(0, frame - 5) * 32
    local w = script.HalfWidth.Value
    game:DrawQuad({
        origin + V(-w, 0, w),
        origin + V(w, 0, w),
        origin + V(-w, 0, -w),
        origin + V(w, 0, -w),
        Image = script.Image.Value,
        ImageTick = math.min(5, frame) * 2,
        Blend = "Add",
        Color = V(tint, tint, tint),
        DepthOffset = script.DepthOffset.Value,
        Owner = script,
    })
end)
