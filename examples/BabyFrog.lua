-- ent_org.c ENTSTROrgUpdateBabyFrog. Coordinates stay local to the
-- log until the player picks up the baby, then follow the player's axes.
local baby = script.Parent
local player = game.Players.Player1
local V = Vector3.new
local floor = math.floor
local mode
local timer
local cell
local direction
local offset
local velocity
local target
local pending
local unit = 65536
local originalScale = baby.Scale
local function reset()
    mode = "Search"
    timer = 0
    cell = 0
    direction = 1
    baby.Visible = false
    pending = nil
end
reset()
baby.Reset:connect(reset)
baby.Touched:connect(function(who)
    if who == player and (mode == "Rest" or mode == "Hop") then
        pending = true
    end
end)

local function place(parent, p)
    -- UpdateFrogMatrix scales the carrier's matrix before the baby
    -- applies its local offset. Keep the same fixed-point rounding.
    local scale = parent.Scale
    local function axis(v)
        return V(floor(v.X * scale), floor(v.Y * scale), floor(v.Z * scale))
    end
    local x = axis(parent.AxisX)
    local y = axis(parent.AxisY)
    local z = axis(parent.AxisZ)
    local d = x * p.X + y * p.Y + z * p.Z
    baby.Position = parent.Position + V(floor(d.X / 4096), floor(d.Y / 4096), floor(d.Z / 4096))
    baby.Scale = originalScale * scale
    baby:SetAxes(parent.AxisX * direction, parent.AxisY, parent.AxisZ * direction)
    baby.Visible = true
end
local function center(log)
    local o = log.BoundsOrigin
    return V(o.X + 128, o.Y - script.LogHeight.Value, o.Z + 128 + 256 * cell) * unit
end
local function rest()
    mode = "Rest"
    timer = script.WaitTicks.Value
    if script.IdleAction then
        baby:Play(script.IdleAction.Value, false)
    end
end
local function jump(log)
    local count = floor(log.BoundsSize.Z / 256)
    if count < 2 then
        return
    end
    if cell + direction < 0 or cell + direction >= count then
        direction = -direction
    end
    cell = cell + direction
    target = center(log)
    mode = "Hop"
    timer = math.max(1, floor(script.HopTicks.Value))
    -- The original adds a constant velocity and snaps on the final tick.
    local dz = (target.Z - offset.Z) / timer
    velocity = V(
        0,
        -floor(script.Gravity.Value * unit * (timer + 1) / 2),
        dz < 0 and math.ceil(dz) or floor(dz)
    )
    baby:Play(script.HopAction.Value, false)
    script.Hop:PlayAt(player.Character, baby.Position)
end
local function carry()
    if player.State == "Dying" or player.State == "GameOver" then
        if baby.PopRing then
            baby:PopRing()
        end
        baby.Visible = false
        mode = "Done"
        return
    end
    if player.State == "Rescued" or player.State == "Complete" then
        -- The map's bf_value is unused. The original awards SCORE_500 here.
        player:AddPoints(script.RescuePoints.Value, false, baby.Position)
        mode = "Done"
        return
    end
    timer = math.max(0, timer - 1)
    if player.Motion.jump and timer == 0 then
        baby:Play(script.HopAction.Value, false)
        timer = script.HopTicks.Value
    end
    place(player.Character, script.CarryOffset.Value)
end

game.Tick:connect(function()
    if not baby.Parent then
        return
    end
    if mode == "Done" or baby.Collected then
        baby.Visible = false
        return
    end
    if mode == "Carry" then
        carry()
        return
    end
    local log = script.Log.Value
    if not log or not log.Parent or not log.BoundsOrigin then
        reset()
        return
    end
    local live = not script.UseMapGroups.Value or workspace.LiveEntities:IsLive(log)
    if mode == "Search" then
        if not live then
            return
        end
        timer = timer + 1
        -- WAIT_TO_SEARCH_AGAIN requires the log to leave and re-enter.
        if script.UseMapGroups.Value and timer < script.SearchPasses.Value then
            mode = "WaitForExit"
            return
        end
        offset = center(log)
        rest()
    elseif mode == "WaitForExit" then
        if not live or not script.UseMapGroups.Value then
            mode = "Search"
        end
        return
    elseif mode == "Rest" then
        if not live then
            reset()
            return
        end
        if timer == 0 then
            jump(log)
        else
            timer = timer - 1
        end
    elseif mode == "Hop" then
        timer = timer - 1
        if timer == 0 then
            offset = target
            rest()
        else
            offset = offset + velocity
        end
    end
    if pending then
        if baby.CollectGoldFrog then
            pending = false
            mode = "Done"
            baby:CollectGoldFrog(player)
            return
        end
        if not script.CarryOffset then
            pending = false
            return
        end
        mode = "Carry"
        timer = 0
        direction = 1
        pending = nil
        baby:Play(script.HopAction.Value, false)
        place(player.Character, script.CarryOffset.Value)
    elseif live then
        place(log, V(floor(offset.X / unit), floor(offset.Y / unit), floor(offset.Z / unit)))
    else
        baby.Visible = false
    end
end)
