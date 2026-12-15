-- ENTSTRJunUpdatePlant. Both countdowns test zero before decrementing.
local plant = script.Parent
local player = game.Players.Player1
local phase
local timer
local sound
local function reset()
    plant:Play(script.SnapAction.Value)
    plant.Playing = false
    phase = "Waiting"
    timer = 0
    sound = 0
end
reset()
plant.Reset:connect(reset)
local function snap()
    local distance = Vector3.lengthInt(player.Character.Position - plant.Position)
    if
        player.State ~= "Rescued"
        and player.State ~= "Complete"
        and distance < script.SoundThreshold.Value ^ 2
    then
        script.Snap:Play()
    end
    sound = script.SoundDelay.Value
end
game.Tick:connect(function()
    if not plant.Parent then
        return
    end
    if phase == "Waiting" then
        if Vector3.lengthInt(player.Character.Position - plant.Position) < script.HitDistance.Value then
            phase = "Preparing"
            timer = script.SnapTicks.Value
        end
    elseif phase == "Preparing" then
        if timer == 0 then
            phase = "Snapping"
            plant.Playing = true
            snap()
        else
            timer = timer - 1
        end
    else
        if phase == "Snapping" then
            local length = plant:GetAnimationLength()
            if plant.AnimationTick % length == length - 1 then
                phase = "Recovery"
                timer = script.RecoveryTicks.Value
            end
        elseif timer == 0 then
            phase = "Waiting"
            plant.AnimationTick = 0
            plant.Playing = false
        else
            timer = timer - 1
        end
        if sound == 0 then
            snap()
        else
            sound = sound - 1
        end
    end
end)
