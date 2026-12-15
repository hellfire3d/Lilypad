-- ent_org.c ENTSTROrgUpdateCrocHead and ENTSTROrgResetCrocHead.
local head = script.Parent
local player = game.Players.Player1
local scale = head.Scale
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
local state
local timer
local soundTimer
local previous
local hit
local function reset()
    hit = nil
    if goal and goal.CoveredBy == head then
        goal.CoveredBy = nil
        if previous then
            goal.Collision = previous
        end
    end
    head.Visible = false
    head.Collision = "None"
    head.Scale = scale
    goal = nil
    previous = nil
    state = "Waiting"
    timer = script.WaitTicks.Value
end
reset()

local function choose()
    -- One draw. A fly, a rescued baby or another guard costs a full wait.
    local item = chooseSlot()
    if not item or not item.Parent or not item.Visible or item.CoveredBy then
        timer = script.WaitTicks.Value
        return
    end
    goal = item
    goal.CoveredBy = head
    head:Teleport(goal.Position + script.Offset.Value)
    head.Visible = true
    head.Scale = scale * script.WarningScale.Value
    head:Play(script.SnapAction.Value)
    state = "Appearing"
    timer = script.WarningTicks.Value
    soundTimer = script.SnapTicks.Value
end

-- COLLIDE.C reacts to the form on contact. ENTSTROrgUpdateCrocHead
-- sees the hit on the following update, after the snap timer.
game.Died:connect(function(who, reason, cause)
    if state == "Guarding" and cause == head then
        hit = true
    end
end)

workspace.LiveEntities:Track(script, function()
    if goal and not goal.Parent then
        reset()
        return
    end
    timer = timer - 1
    if state == "Waiting" then
        if timer < 0 then
            choose()
        end
    elseif state == "Appearing" then
        if player.State == "Rescued" or not goal.Visible then
            reset()
            return
        end
        if timer <= 0 then
            head:Teleport(head.Position + script.Advance.Value)
            head.Scale = scale
            head.Collision = "Platform"
            previous = goal.Collision
            goal.Collision = "None"
            state = "Guarding"
            timer = script.GuardTicks.Value
        end
    elseif state == "Guarding" then
        if timer < 0 then
            reset()
            return
        end
        soundTimer = soundTimer - 1
        if soundTimer <= 0 then
            soundTimer = script.SnapTicks.Value
            script.Snap:PlayAt(player.Character, head.Position)
        end
        if hit then
            -- FrogKill ignores the second request while FROG_MUST_DIE is set.
            script.Munch:Play()
            state = "Reset"
            timer = script.ResetTicks.Value
            hit = nil
        end
    elseif timer <= 0 then
        reset()
    end
end, reset)
