-- script_org_crocodile and script_jun_crocodile. The deadly square is
-- present in both actions. WAIT_UNTIL_TIMER tests before the increment.
local croc = script.Parent
local player = game.Players.Player1
local snapping
local timer
local function reset()
    snapping = false
    timer = 0
end
local function create()
    croc:Play(script.SwimAction.Value)
end
reset()
workspace.LiveEntities:TrackMesh(script, function()
    if timer >= (snapping and script.SnapTicks.Value or script.SwimTicks.Value) then
        timer = 0
        snapping = not snapping
        croc:Play(snapping and script.SnapAction.Value or script.SwimAction.Value)
        if not snapping then
            script.Snap:PlayAt(player.Character, croc.Position)
        end
    end
    timer = timer + 1
end, reset, create)
