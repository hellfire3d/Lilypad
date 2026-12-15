-- ENTSTRJunUpdateRopeBridge. A broken bridge stays down until level reset.
local bridge = script.Parent
local player = game.Players.Player1
local hits
local delay
local origin = bridge.Position
local fallSpeed
local water
local function reset()
    hits = 0
    delay = nil
    bridge.Collision = "Platform"
    if script.FallAction then
        bridge:Play(script.FallAction.Value, false)
        bridge.Playing = false
    else
        -- ENTSTRForUpdateBreakingBranch uses a rigid mesh and gravity.
        bridge.Position = origin
        fallSpeed = 0
        water = nil
    end
end
reset()
bridge.Reset:connect(reset)
bridge.Landed:connect(function()
    if delay then
        return
    end
    hits = hits + 1
    if hits >= script.Hits.Value then
        delay = script.FallDelay.Value
    end
end)
game.Tick:connect(function()
    if water and bridge.Position.Y < water then
        fallSpeed = fallSpeed + script.Gravity.Value
        bridge.Position = bridge.Position + Vector3.new(0, fallSpeed, 0)
        if bridge.Position.Y >= water then
            bridge.Position = Vector3.new(origin.X, water - 20, origin.Z)
            water = nil
        end
    end
    if not bridge.Parent or not delay or bridge.Collision == "None" then
        return
    end
    if delay > 0 then
        delay = delay - 1
        return
    end
    bridge.Collision = "None"
    if script.FallAction then
        bridge.Playing = true
    else
        water = game:HeightAt(origin)
    end
    local m = player.Motion
    if m.support ~= bridge then
        return
    end
    m:detach()
    m.speed = Vector3.new(0, 0, 0)
    m.jump = { mode = "Freefall", falling = true }
    m.cell = nil
    m.forbidden = nil
    m.slide = nil
    m.freeSlide = nil
    player.AnimationRequested:fire("Freefall")
end)
