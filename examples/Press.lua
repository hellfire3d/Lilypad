-- ENTSTRSwpUpdatePress retains the overshoot at both ends.
local press = script.Parent
local origin = press.Position
local sign = script.Direction.Value == 0 and -1 or 1
local delay
local step
local distance
local function reset()
    delay = script.DelayTicks.Value
    step = math.floor(script.Speed.Value / 256)
    distance = 0
    press.Position = origin
end
reset()
press.Reset:connect(reset)
game.Tick:connect(function()
    if delay >= 0 then
        delay = delay - 1
        return
    end
    distance = distance + step
    if distance < 0 or distance > script.Distance.Value then
        step = -step
    end
    press.Position = origin + Vector3.new(0, distance * sign, 0)
end)
