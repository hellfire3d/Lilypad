-- ent_sky.c rubber balloons return when vacated. Helium rises until it pops.
local balloon = script.Parent
local player = game.Players.Player1
local origin = balloon.Position
local helium = script.Helium.Value
local rising
local offset
local phase
local function reset()
    rising = false
    offset = 0
    phase = 0
    balloon.Visible = true
    balloon.Position = origin
    balloon.Collision = "Platform"
end
reset()
balloon.Reset:connect(reset)
balloon.Landed:connect(function()
    if helium and not rising then
        rising = true
        offset = 0
    end
end)
game.Tick:connect(function()
    if not balloon.Visible then
        return
    end
    local m = player.Motion
    if rising then
        offset = offset - script.Speed.Value
    elseif helium then
        offset = offset + (phase < 10 and 5 or -5)
        phase = (phase + 1) % 20
    elseif m.support == balloon then
        offset = offset + script.Speed.Value
    else
        offset = math.max(0, offset - script.Speed.Value)
    end
    balloon.Position = origin + Vector3.new(0, offset, 0)
    if math.abs(offset) < script.Distance.Value then
        return
    end
    balloon.Visible = false
    balloon.Collision = "None"
    if m.support == balloon then
        m:detach()
        m.speed = Vector3.new(0, 0, 0)
        m.jump = { mode = "Freefall", falling = true }
        m.cell = nil
        m.forbidden = nil
        player.AnimationRequested:fire("Freefall")
    end
end)
