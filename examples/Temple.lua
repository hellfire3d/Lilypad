-- gamesys.C GameMainloopEndOfGameSetup / GameMainloopEndOfGameUpdate.
-- The original advances one mode per update and tests counters before subtracting.
local player = game.Players.Player1
local camera = workspace.Camera
local V = Vector3.new
local floor = math.floor
local door = script.Door and script.Door.Value
local center = script.CenterFrog.Value
local closed = door and door.Position
local phase
local remaining
local goals
local slots
local index
local slot
local velocity
local allGold

local function enter(nextPhase, ticks)
    phase = nextPhase
    remaining = ticks or 0
end
local function focus(point)
    local view = player.View
    view.focus = point
    view.zone = nil
    view:locate(point)
end
local function moveTo(target)
    local view = player.View
    view.focus = view.focus or player.Character.Position
    local d = target - view.focus
    local function step(n)
        return floor(player.Motion.div(n * 65536, script.TravelTicks.Value) / 65536)
    end
    velocity = V(step(d.X), step(d.Y), step(d.Z))
end
local function rumble(strength, ticks)
    script.Rumble:Play()
    camera:Shake(strength, ticks, script.ShakeFrequency.Value)
end

local function reset()
    phase = nil
    goals = nil
    player.ClockPaused = not door
    if door then
        door.Position = closed
        door.Collision = "Trigger"
    else
        phase = "Explore"
        goals = {}
    end
end
reset()
player.Restarted:connect(reset)
function player:OnGoalsCleared(rescued)
    self.ClockPaused = true
    goals = rescued
    focus(script.Entrance.Value)
    enter("Entrance", script.DoorDelay.Value)
end
center.Touched:connect(function(who)
    if who ~= player or phase ~= "Explore" or player.State ~= "Playing" then
        return
    end
    local frog = player.Character
    local m = player.Motion
    slots = {}
    for _, item in ipairs(script:GetChildren()) do
        if item.Raise then
            slots[#slots + 1] = item
        end
    end
    if not door then
        if player.RecordResult then
            player:RecordResult(goals)
        else
            player.BestScore = player.Score - player.StartScore
        end
    end
    player.State = "Complete"
    if player.RecordGold then
        player:RecordGold(false)
    else
        player.GoldFrog = true
    end
    local p = frog.Position
    frog.Position = V(p.X, center.Position.Y, p.Z)
    m.pos = V(m.pos.X, center.Position.Y * m.unit, m.pos.Z)
    m:beginHop(2, false, { Ticks = script.HopTicks.Value, Forced = true })
    enter("Return", script.GoldDelay.Value)
end)

game.PostSimulation:connect(function()
    if not phase or phase == "Explore" then
        return
    end
    local view = player.View
    if remaining > 0 then
        if phase == "Open" then
            door.Position = door.Position - V(0, script.DoorStep.Value, 0)
        elseif phase == "Travel" or phase == "Portal" or phase == "Exit" then
            view.focus = view.focus + velocity
        elseif phase == "Raise" then
            if remaining == floor(script.RaiseTicks.Value / 2) then
                slot.Reveal:fire()
            end
            slot:Raise(velocity)
        end
        remaining = remaining - 1
        return
    end
    if phase == "Entrance" then
        enter("Rumble")
    elseif phase == "Rumble" then
        rumble(script.DoorShake.Value, script.DoorTicks.Value)
        enter("Open", script.DoorTicks.Value)
    elseif phase == "Open" then
        door.Collision = "None"
        enter("Explore")
        player:Respawn("Checkpoint")
    elseif phase == "Return" then
        index = 0
        enter("Next")
    elseif phase == "Next" then
        index = index + 1
        slot = slots[index]
        if slot then
            moveTo(slot.Target.Value)
            enter("Travel", script.TravelTicks.Value)
        else
            enter("Raised")
        end
    elseif phase == "Travel" then
        focus(slot.Target.Value)
        rumble(script.RaiseShake.Value, script.RaiseTicks.Value)
        velocity = V(0, -floor(script.RaiseDistance.Value / script.RaiseTicks.Value), 0)
        enter("Raise", script.RaiseTicks.Value)
    elseif phase == "Raise" then
        enter("Next")
    elseif phase == "Raised" then
        allGold = #slots > 0
        for _, item in ipairs(slots) do
            if not item.Gold.Value.Visible then
                allGold = false
            end
        end
        enter("FinalView")
    elseif phase == "FinalView" then
        moveTo(allGold and script.Exit.Value or script.Portal.Value)
        if allGold then
            view.zone = nil
            view:locate(view.focus)
        end
        enter(allGold and "Exit" or "Portal", script.TravelTicks.Value)
    elseif phase == "Portal" then
        focus(script.Portal.Value)
        enter("Hold", script.RaiseTicks.Value)
    elseif phase == "Hold" or phase == "Exit" then
        phase = nil
        if script.ExitSequence and script.ExitSequence.Run then
            script.ExitSequence:Run(allGold, slots, goals)
        else
            player.LevelCompleted:fire(goals)
        end
    end
end)
