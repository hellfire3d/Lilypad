-- tempopt.c LevelCompleteStartup and LevelCompleteUpdate.
local player = game.Players.Player1
local results = script.Target.Value
local age
local function digits(prefix, count, value)
    for i = count, 1, -1 do
        local digit = results[prefix .. i]
        if digit then
            digit.Image = script["Digit" .. (value % 10)].Value
        end
        value = math.floor(value / 10)
    end
end

player.LevelCompleted:connect(function(goals)
    if player.ZoneKey then
        player.ZoneGold = player.ZoneGold or player.NewGold
        if results.GoldFrog then
            results.GoldFrog.Visible = player.NewGold == true
                or (script.ZoneEnd.Value and player.ZoneGold == true)
        end
        player.NewGold = false
        if script.ZoneEnd.Value then
            player.ZoneGold = false
        end
    end
    local total = 0
    local shown = {}
    for _, goal in ipairs(goals) do
        shown[goal.Slot] = true
        digits("Time" .. goal.Slot .. "_", 2, goal.RescueSeconds)
        total = total + goal.RescueSeconds
    end
    for _, item in ipairs(results:GetChildren()) do
        local slot = item.Name:match("^Baby(%d+)$")
            or item.Name:match("^Seconds(%d+)$")
            or item.Name:match("^Time(%d+)_%d+$")
        if slot and #goals > 0 then
            item.Visible = shown[tonumber(slot)] == true
        end
    end
    digits("Total", 3, total)
    digits("Score", 6, player.BestScore)
    script.GameplayGui.Value.Enabled = false
    results.Enabled = true
    results.Confirm.Visible = false
    age = 0
    script.Fanfare:Play()
end)

game.Tick:connect(function(tick)
    if not age then
        return
    end
    age = age + 1
    results.Confirm.Visible = age >= script.ConfirmDelay.Value
        and math.floor(tick / math.max(1, script.BlinkTicks.Value)) % 2 == 0
end)

player.Restarted:connect(function()
    if not age then
        return
    end
    age = nil
    script.Fanfare:Stop()
    results.Enabled = false
    script.GameplayGui.Value.Enabled = true
end)

game.KeyPressed:connect(function(key)
    if not age or age < script.ConfirmDelay.Value or key ~= script.ConfirmKey.Value then
        return
    end
    local values = { Score = player.Score, Lives = player.Lives, NextLifeScore = player.NextLifeScore }
    if player.ZoneKey and player.ZoneGold then
        values[player.ZoneKey] = 1
    end
    if script.NextLevel.Value ~= "" and game:LoadLevel(script.NextLevel.Value, values) then
        return
    end
    player:Restart()
end)
