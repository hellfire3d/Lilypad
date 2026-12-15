-- ENTSTRSwpUpdateSquirt applies the delay once, then repeats the drop.
local item = script.Parent
local origin = item.Position
local delay = script.DelayTicks.Value
local remaining
local step
item.Reset:connect(function()
    delay = script.DelayTicks.Value
    remaining = nil
    item.Position = origin
end)
game.Tick:connect(function()
    if delay >= 0 then
        delay = delay - 1
        return
    end
    if not remaining then
        remaining = script.DropTime.Value
        local delta = script.Target.Value - origin
        local function component(x)
            return math.floor(game.Players.Player1.Motion.div(x * 65536, remaining) / 65536)
        end
        step = Vector3.new(component(delta.X), component(delta.Y), component(delta.Z))
    elseif remaining == 0 then
        item:Teleport(origin)
        remaining = nil
    else
        item.Position = item.Position + step
        remaining = remaining - 1
    end
end)
