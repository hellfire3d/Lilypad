-- ENTSTRDesUpdateCrocHead
local head = script.Parent
local player = game.Players.Player1
local origin = head.Position
local state
local wait
local y
local function reset()
    state = "Submerged"
    wait = script.Submerged.Value
    y = 0
    head.Position = origin
    head:Play("Action0", false)
    head.Playing = false
end
reset()
head.Reset:connect(reset)
game.Tick:connect(function()
    if state == "Rising" then
        y = y - script.Speed.Value
        if y < -script.Height.Value then
            y = -script.Height.Value
            wait = script.Wait.Value
            state = "Waiting"
        end
    elseif state == "Falling" then
        y = y + script.Speed.Value
        if y > 0 then
            state = "Submerged"
            wait = script.Submerged.Value
        end
    else
        if state == "Snapping" and wait == 10 then
            head:Play("Action0", false)
        end
        wait = wait - 1
        if wait == 0 then
            if state == "Submerged" then
                state = "Rising"
            elseif state == "Waiting" and script.Bites.Value then
                state = "Snapping"
                wait = 10
            elseif state == "Pause" then
                state = "Falling"
            else
                state = "Pause"
                wait = script.Pause.Value
            end
        end
    end
    head.Position = origin + Vector3.new(0, y, 0)
    if (state == "Submerged" or state == "Snapping") and player.Motion.support == head then
        player:Die("Bitten")
    end
end)
