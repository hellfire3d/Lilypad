local hud = script.Target.Value
local player = game.Players.Player1
local goals = player:GetCheckpoints()
local timer = hud.Timer
local fill = timer.Fill
local firstGoal = hud.Goal1 and hud.Goal1.Position or UDim2.new(0, 16, 1, -44)
local lastBeat
local function countdown()
    local t = player.Time
    if player.State ~= "Playing" or player.StartTimer > 0 or t > 300 then
        return
    end
    if t == script.TimeoutCueTicks.Value then
        script.TimeOut:Play()
        player.TimeoutWarning:fire()
    end
    local beat = math.floor(t / 15)
    if beat ~= lastBeat and beat > 0 then
        if beat % 2 == 1 then
            script.ClockTick:Play()
        else
            script.ClockTock:Play()
        end
    end
    lastBeat = beat
end
game.Died:connect(function(who, reason)
    if who ~= player or reason ~= "Timeout" then
        return
    end
    hud.Timeout.Visible = true
    wait(script.MessageTicks.Value)
    hud.Timeout.Visible = false
end)
game.Respawned:connect(function()
    for _, goal in ipairs(goals) do
        local icon = hud["Goal" .. goal.Slot]
        if icon then
            icon.Visible = false
        end
    end
    goals = player:GetCheckpoints()
    lastBeat = nil
    hud.Timeout.Visible = false
end)
local function updateTimer()
    local fraction = math.min(player.Time / math.max(1, script.BarSeconds.Value * 30), 1)
    local shade = math.floor(192 * fraction)
    local inset = fill.Position.X
    local width = UDim.new((1 - 2 * inset.Scale) * fraction, -2 * inset.Offset * fraction)
    fill.Size = UDim2.new(width, fill.Size.Y)
    fill.EndColor = Vector3.new(224 - shade, 32 + shade, 32)
    local seconds = math.ceil(player.Time / 30)
    local warning = seconds <= math.min(99, script.WarningSeconds.Value)
        and player.State ~= "Rescued"
        and player.State ~= "Complete"
    timer.Tens.Visible = warning
    timer.Units.Visible = warning
    if warning then
        countdown()
        timer.Tens.Image = script["Digit" .. math.floor(seconds / 10)].Value
        timer.Units.Image = script["Digit" .. (seconds % 10)].Value
        -- HUD.C uses a 128-based texture multiplier. GUI white is 255.
        local tint = Vector3.new((player.Time % 30) * 3 * 255 / 128, 0, 0)
        timer.Tens.Color = tint
        timer.Units.Color = tint
    end
end

local function updateLives()
    local spare = math.max(0, math.min(9, player.Lives - 1))
    local triples = math.max(0, math.floor((spare - 1) / 3))
    for i = 1, 2 do
        hud["TripleLife" .. i].Visible = i <= triples
    end
    for i = 1, 3 do
        hud["Life" .. i].Visible = i <= spare - triples * 3
    end
end

local function update()
    hud.ScorePanel.Score.Text = tostring(player.Score)
    updateTimer()
    updateLives()
    local x = firstGoal.X
    for _, goal in ipairs(goals) do
        local icon = hud["Goal" .. goal.Slot]
        if icon then
            icon.Visible = goal.RescueTicks ~= nil and goal ~= player.PendingGoal
        end
        if icon and icon.Visible then
            icon.Position = UDim2.new(x, firstGoal.Y)
            x = x + icon.Size.X
        end
    end
end
update()
game.Tick:connect(update)
