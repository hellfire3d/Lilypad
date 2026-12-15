-- ent_sub.c script_sub_lilly_pad. A full turn is 4096 angle units.
-- scripter.c writes a matrix only for a nonzero angle. At the end of
-- the turn the last matrix survives the wrap and the ENDLOOP tick.
local pad = script.Parent
local start = pad.Yaw
local angle = 0
local loopEnd = false
-- ScriptCBSubLillyPad consumes the hit on the following entity update.
pad.Landed:connect(function()
    wait(1)
    script.Splash:Play()
end)
pad.Reset:connect(function()
    angle = 0
    loopEnd = false
end)
game.Tick:connect(function()
    if loopEnd then
        loopEnd = false
        return
    end
    local step = script.AngularStep.Value
    if step == 0 then
        return
    end
    angle = angle + step
    if math.abs(angle) >= 4096 then
        angle = 0
        loopEnd = true
        return
    end
    pad.Yaw = start + angle * 360 / 4096
end)
