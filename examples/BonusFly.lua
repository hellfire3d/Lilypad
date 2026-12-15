-- ent_org.c ENTSTROrgChooseRandomCheckPoint tries exactly one slot.
local fly = script.Parent
local player = game.Players.Player1
local function chooseSlot()
    local slots = {}
    local last = 0
    local group = script.Goals.Value
    if not group or not group.Parent then
        return
    end
    for _, item in ipairs(group:GetChildren()) do
        if
            item.ClassName == "MeshEntity"
            and type(item.Slot) == "number"
            and (item.Collision == "Checkpoint" or item.CoveredBy)
        then
            slots[item.Slot] = item
            last = math.max(last, item.Slot)
        end
    end
    if last > 0 then
        return slots[1 + workspace.Random:Next() % last]
    end
end

local goal
local timer
local function hide()
    if goal and goal.CoveredBy == fly then
        goal.CoveredBy = nil
    end
    goal = nil
    timer = script.WaitTicks.Value
    fly.Visible = false
    fly.Targeted = false
    fly.Grabbed = false
end
hide()
game.Respawned:connect(function(_, reason)
    if reason == "Restart" then
        hide()
    end
end)
game.PickupEaten:connect(function(item)
    -- OrgFlyCallBack overrides the generic score for this sprite.
    if item == fly then
        player:AddPoints(script.Points.Value)
    end
end)
workspace.LiveEntities:Track(script, function()
    if timer > 0 then
        timer = timer - 1
        if goal and not fly.Visible then
            script.Gulp:Play()
            hide()
        end
        return
    end
    if goal then
        hide()
        return
    end
    local candidate = chooseSlot()
    if not candidate or not candidate.Parent or not candidate.Visible or candidate.CoveredBy then
        timer = script.WaitTicks.Value
        return
    end
    goal = candidate
    timer = script.VisibleTicks.Value
    goal.CoveredBy = fly
    fly.Position = goal.Position + script.Offset.Value
    fly.Visible = true
end, hide)
