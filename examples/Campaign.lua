-- GameColdInitialise keeps gold ownership across games. The two display
-- flags in LevelCompleteStartup belong only to this playthrough.
local player = game.Players.Player1
local record = "Level." .. script.LevelKey.Value .. "."
local goldKey = "Gold." .. script.Theme.Value
player.BestScore = game.Progress[record .. "Score"]
player.ZoneKey = "ZoneGold." .. script.Theme.Value
player.ZoneGold = game.Arrival[player.ZoneKey] == 1 or game.Arrival.GoldFrog == 1

function player:HasGold(theme)
    return game.Progress["Gold." .. theme] == 1
end
function player:RecordGold(award)
    self.GoldFrog = true
    if award then
        self.NewGold = true
    end
    if not self.IsDemo then
        game:SaveProgress({ [goldKey] = 1 })
    end
end

-- GameMainloopSingleCompleteUpdate stores the five times from the run
-- that earned the best score. A tie leaves the old times intact.
function player:RecordResult(goals)
    local score = self.Score - self.StartScore
    if self.IsDemo or (self.BestScore and score <= self.BestScore) then
        return
    end
    self.BestScore = score
    local changes = { [record .. "Score"] = score }
    -- The Jungle revisit shares the first map's record and has no rescues.
    if #goals == 0 then
        for i = 1, 5 do
            changes[record .. "Time" .. i] = 0
        end
    end
    for _, goal in ipairs(goals) do
        changes[record .. "Time" .. goal.Slot] = goal.RescueSeconds
    end
    game:SaveProgress(changes)
end

player.GoldFrog = player:HasGold(script.Theme.Value) or player.ZoneGold
local function revisit(arrival)
    if player.IsDemo or script.RevisitLevel.Value == "" or not player:HasGold(script.Theme.Value) then
        return
    end
    local transfer = { Revisiting = 1 }
    for key, value in pairs(arrival) do
        transfer[key] = value
    end
    game:LoadLevel(script.RevisitLevel.Value, transfer)
end
if game.Arrival.Revisiting ~= 1 then
    revisit(game.Arrival)
end
if player.GoldFrog and player.GoldReward then
    player.GoldReward:RestoreGold()
end
player.Restarted:connect(function()
    revisit({})
    player.ZoneGold = false
    player.NewGold = false
    if player.GoldFrog and player.GoldReward then
        player.GoldReward:RestoreGold()
    end
end)
