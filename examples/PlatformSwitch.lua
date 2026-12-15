-- VolColourTriggerEntityCallback and the one-shot trigger in SKY3.
local switch = script.Parent
local balloon = script.Mode.Value == 3
local pressed
local touching
local cooldown
local on
local function reset()
    pressed = false
    touching = false
    cooldown = 0
    on = false
    switch.Visible = true
    switch.Collision = "Trigger"
    if not balloon then
        switch:Play("Action1", false)
        switch.Playing = false
        switch.ImageStep = 0
        switch.ImageTick = 0
    end
end
reset()
switch.Reset:connect(reset)
switch.Touched:connect(function(player)
    touching = true
    if pressed or cooldown > 0 or player.State ~= "Playing" then
        return
    end
    pressed = true
    for _, link in ipairs(script.Targets:GetChildren()) do
        local platform = link.Value
        if balloon then
            platform.RunnerActive = true
        elseif script.Mode.Value == 1 then
            platform.Backwards = not platform.Backwards
        else
            -- Both START and FREEZE toggle movement in the retail Volcano callback.
            platform.RunnerActive = not platform.RunnerActive
        end
    end
    if balloon then
        switch.Visible = false
        switch.Collision = "None"
    else
        on = not on
        switch.ImageTick = on and 1 or 0
        switch:Play("Action0", false)
        cooldown = script.Cooldown.Value - 2
    end
end)
game.Tick:connect(function()
    if balloon then
        return
    end
    cooldown = math.max(0, cooldown - 1)
    if pressed and not touching and cooldown == 0 then
        switch:Play("Action1", false)
        pressed = false
        cooldown = script.Cooldown.Value
    end
    touching = false
end)
