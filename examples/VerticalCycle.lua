-- scripter.c DEVIATE and RETURN_DEVIATE shift signed speeds each tick.
local item = script.Parent
local player = game.Players.Player1
local origin = item.Position
local offset
local descending
local wait
local function reset()
    offset = 0
    descending = true
    wait = script.InitialDelay.Value + script.TopDelay.Value
    item.Position = origin
end
reset()
item.Reset:connect(reset)
game.Tick:connect(function()
    if wait > 0 then
        wait = wait - 1
        return
    end
    local death
    if descending then
        offset = offset + math.floor(script.DownSpeed.Value / 256)
        if offset >= script.Distance.Value then
            offset = script.Distance.Value
            descending = false
            wait = script.BottomDelay.Value
            if script.DrownAtBottom.Value then
                death = "Drown"
            end
        end
    else
        offset = offset + math.floor(-script.UpSpeed.Value / 256)
        if offset <= 0 then
            offset = 0
            descending = true
            wait = script.TopDelay.Value
            if script.CrushAtTop.Value then
                death = "Squished"
            end
        end
    end
    item.Position = origin + Vector3.new(0, offset, 0)
    if death and player.Motion.support == item then
        player:Die(death)
    end
end)
