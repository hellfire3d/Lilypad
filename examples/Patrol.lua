-- ENTSTRSubUpdateDog. UpdateLiveEntities consumes the preceding frog tick's hit.
local dog = script.Parent
local actions = script.Actions
local state = "Waiting"
local remaining = script.WaitTicks.Value
local hit
local function reset()
    state = "Waiting"
    remaining = script.WaitTicks.Value
    hit = nil
end
local function create()
    dog.RunnerActive = false
    dog:Play(actions.RunAction.Value)
end
local function walk()
    state = "Walking"
    dog.RunnerActive = true
    dog:Play(actions.RunAction.Value)
end

-- FormCollision applies the tile reaction now. The bite uses this
-- frame's transform, before the runner advances again.
game.Died:connect(function(player, reason, cause)
    if cause ~= dog then
        return
    end
    if state == "Walking" or state == "Falling" then
        hit = {
            frog = player.Character,
            position = dog.Position + dog:WorldVector(script.MouthOffset.Value * dog.Scale),
            x = dog.AxisZ * -1,
            y = dog.AxisY,
            z = dog.AxisX,
        }
    end
end)

workspace.LiveEntities:TrackMesh(script, function()
    if state == "Waiting" then
        if remaining <= 0 then
            state = "Walking"
            dog.RunnerActive = true
            local d = dog.Position - game.Players.Player1.Character.Position
            if Vector3.lengthInt(d) < script.BarkDistance.Value then
                script.Bark:Play()
            end
        else
            remaining = remaining - 1
        end
    elseif state == "Walking" then
        if dog.Turned then
            state = "Waiting"
            remaining = script.WaitTicks.Value
            dog.RunnerActive = false
        end
        if workspace.Random:OneIn(script.FallChance.Value) then
            state = "Falling"
            remaining = script.FallTicks.Value
            dog.RunnerActive = false
            dog:Play(actions.FallAction.Value)
        end
    else
        remaining = remaining - 1
        if remaining <= 0 then
            walk()
        end
    end
    if hit then
        script.Bite:Play()
        state = "Biting"
        remaining = script.BiteTicks.Value
        dog.RunnerActive = false
        dog:Play(actions.BiteAction.Value)
        hit.frog:Teleport(hit.position)
        hit.frog:SetAxes(hit.x, hit.y, hit.z)
        hit = nil
    end
end, reset, create)
