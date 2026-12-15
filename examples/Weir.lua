-- script_swp_weir_rotate multiplies the Z quarter-turn by a world X rotation.
local wheel = script.Parent
local start = wheel.Pitch
local angle = 0
local loopEnd = false
wheel.Reset:connect(function()
    angle = 0
    loopEnd = false
end)
game.Tick:connect(function()
    if loopEnd then
        loopEnd = false
        return
    end
    angle = angle + script.AngularStep.Value
    if math.abs(angle) >= 4096 then
        angle = 0
        loopEnd = true
    else
        wheel.Pitch = start + angle * 360 / 4096
    end
end)
