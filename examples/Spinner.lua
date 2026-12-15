-- script_vol_spinner rotates about local Z in 4096 units per turn.
local item = script.Parent
local angle = 0
item.Reset:connect(function()
    angle = 0
end)
game.Tick:connect(function()
    angle = (angle + script.Step.Value) % 4096
    item.Roll = angle * 360 / 4096
end)
