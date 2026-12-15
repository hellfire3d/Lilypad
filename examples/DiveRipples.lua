-- TurtleSplashAnimList holds the last ripple image through three fade steps.
local V = Vector3.new
function script:Draw(controller, age)
    local delay = math.max(0, script.DelayTicks.Value)
    if age < delay then
        return age + 1
    end
    local frame = math.floor((age - delay) / math.max(1, script.FrameTicks.Value))
    if frame >= 9 then
        return
    end
    local tint = 128 - math.max(0, frame - 5) * 32
    local item = controller.Parent
    local ripple = controller.Ripple
    local w = ripple.HalfWidth.Value
    -- MR_SPRT rotates the sprite offset and the four corners separately.
    local a = item:WorldVector(V(-w, 0, w))
    local b = item:WorldVector(V(w, 0, w))
    local c = item:WorldVector(V(-w, 0, -w))
    local d = item:WorldVector(V(w, 0, -w))
    local count = ripple.Count.Value
    for i = 1, count do
        local offset = ripple.RippleOffset.Value
        if count > 1 then
            offset = offset + V(0, 0, (i - (count + 1) / 2) * ripple.ShellSpacing.Value)
        end
        local p = item.Position + item:WorldVector(offset)
        game:DrawQuad({
            p + a,
            p + b,
            p + c,
            p + d,
            Image = ripple.Image.Value,
            ImageTick = math.min(5, frame) * 2,
            Blend = "Add",
            Color = V(tint, tint, tint),
            DepthOffset = ripple.DepthOffset.Value,
            Owner = controller,
            Section = i,
        })
    end
    return age + 1
end
