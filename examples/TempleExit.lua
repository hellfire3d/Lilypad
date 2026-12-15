-- JunJumpGoldFrog and ENTSTRJunUpdateGoldFrog. Gold frogs add whole map
-- units to their matrix each tick. Only the velocity keeps its fraction.
local player = game.Players.Player1
local temple = script.Parent
local V = Vector3.new
local floor = math.floor
local direction = { N = 0, E = 1, S = 2, W = 3 }
local door = temple.GoldDoor.Value
local center = temple.CenterFrog.Value
local closed = door.Position
local start = center.Position
local generation = 0
player.Restarted:connect(function()
    generation = generation + 1
    door.Position = closed
    center.Position = start
    center:SetAxes(center.BasisX, center.BasisY, center.BasisZ)
    center:Play("Excited")
    script.Fade.Value.Enabled = false
end)

local function hop(actor, dir, n, run)
    local m = player.Motion
    local p = actor.Position
    local goal = V(m.center(p.X), 0, m.center(p.Z)) + m.step[dir]
    for _, cell in ipairs(game:StackAt(goal.X, goal.Z) or {}) do
        if m.flag(cell, 1) then
            goal = V(goal.X, cell.Height, goal.Z)
            local d = goal - p
            local dx = floor(m.div(d.X * 65536, n) / 65536)
            local dz = floor(m.div(d.Z * 65536, n) / 65536)
            local dy = m.div(d.Y * 65536, n + 1) - 8 * 65536 * (n + 1)
            actor:Play(script.Action.Value, false)
            for tick = 1, n do
                wait(1)
                if run ~= generation then
                    return
                end
                dy = dy + 16 * 65536
                actor.Position = actor.Position + V(dx, floor(dy / 65536), dz)
                actor:SetAxes(Vector3.rotationAxes(V(0, dir * 1024, 0)))
            end
            wait(1)
            if run ~= generation then
                return
            end
            actor.Position = goal
            actor.AnimationTick = 0
            actor.Playing = false
            return
        end
    end
    wait(1)
end

local function leave(slots, run)
    workspace.Camera:Shake(temple.DoorShake.Value, temple.DoorTicks.Value, temple.ShakeFrequency.Value)
    for i = 1, temple.DoorTicks.Value do
        wait(1)
        if run ~= generation then
            return
        end
        door.Position = door.Position - V(0, temple.DoorStep.Value, 0)
    end
    wait(1)
    for i = 1, #slots + 1 do
        wait(2)
        if run ~= generation then
            return
        end
        local actor = slots[i] and slots[i].Gold.Value or center
        local route = slots[i] and slots[i].Route.Value or script.CenterRoute.Value
        player.View.mode = "Fixed"
        for j = 1, #route do
            local dir = assert(direction[route:sub(j, j)], "Use N, E, S or W in a temple route")
            -- The central route fills all 13 entries and has no -1 sentinel.
            local final = j == #route and actor ~= center
            hop(actor, dir, final and script.FinalHopTicks.Value or temple.HopTicks.Value, run)
            if run ~= generation then
                return
            end
        end
    end
    local route = script.PlayerRoute.Value
    local m = player.Motion
    wait(2)
    for j = 1, #route do
        while run == generation and m.jump do
            wait(1)
        end
        if run ~= generation then
            return
        end
        local dir = assert(direction[route:sub(j, j)], "Use N, E, S or W in the player route")
        m:beginHop(
            dir,
            false,
            { Ticks = j == #route and script.FinalHopTicks.Value or temple.HopTicks.Value }
        )
        wait(1)
    end
end

function script:Run(allGold, slots, goals)
    local run = generation
    if allGold then
        leave(slots, run)
    end
    if run ~= generation then
        return
    end
    for i = 1, self.HoldTicks.Value + 1 do
        wait(1)
        if run ~= generation then
            return
        end
        local amount = math.min(255, floor(i * 255 / math.max(1, self.FadeTicks.Value)))
        self.Fade.Value.Enabled = true
        self.Fade.Value.Curtain.Color = V(amount, amount, amount)
    end
    wait(1)
    if run ~= generation then
        return
    end
    local level = allGold and self.OutroLevel.Value or self.CreditsLevel.Value
    if level ~= "" and game:LoadLevel(level, { Score = player.Score }) then
        return
    end
    self.Fade.Value.Enabled = false
    player.LevelCompleted:fire(goals)
end
