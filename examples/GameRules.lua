local player = game.Players.Player1
local frog = player.Character
local goals
local slots
local pickups = {}
player.ScoreAwarded = game:CreateSignal()
player.AnimationRequested = game:CreateSignal()
player.TimeoutWarning = game:CreateSignal()
player.HelpRequested = game:CreateSignal()
player.Restarted = game:CreateSignal()
player.LevelCompleted = game:CreateSignal()
player.PowerUps = {}

-- FROG.C FrogCollectCheckPoint records each form slot once. Other
-- children in the folder (scripts, settings, sounds) are not goals.
local function loadCheckpoints()
    goals = {}
    slots = {}
    local group = script.Goals.Value
    if not group then
        return
    end
    for _, item in ipairs(group:GetChildren()) do
        -- Guard temporarily masks collision until the respawn reset.
        if item.ClassName == "MeshEntity" and (item.Collision == "Checkpoint" or item.CoveredBy) then
            local slot = item.Slot
            assert(
                type(slot) == "number" and slot > 0 and slot % 1 == 0,
                item.Name .. " needs a positive integer Slot"
            )
            assert(not slots[slot], "Duplicate checkpoint Slot " .. slot .. " on " .. item.Name)
            slots[slot] = item
            goals[#goals + 1] = item
        end
    end
    table.sort(goals, function(a, b)
        return a.Slot < b.Slot
    end)
end

function player:GetCheckpoints()
    return { unpack(goals) }
end

for _, item in ipairs(workspace:GetDescendants()) do
    if (item.ClassName == "SpriteBillboard" or item.ClassName == "MeshEntity") and item.Tongueable then
        pickups[item] = item.Visible
    end
end

function player:Respawn(reason)
    player.Time = script.Seconds.Value * 30
    player.TimerSpeed = 65536
    player.ElapsedTicks = 0
    player.TimeoutCount = 0
    player.State = "Playing"
    game.Respawned:fire(player, reason)
end

function player:Restart()
    local reason = self.State and "Restart" or "Start"
    self.Restarted:fire()
    loadCheckpoints()
    self.Score = 0
    self.Lives = script.StartingLives.Value
    self.Rescued = 0
    game.PlayTicks = 0
    self.NextLifeScore = script.LifeAwardScore.Value
    if reason == "Start" then
        self.Score = game.Arrival.Score or self.Score
        self.Lives = game.Arrival.Lives or self.Lives
        self.NextLifeScore = game.Arrival.NextLifeScore or self.NextLifeScore
    end
    self.StartScore = self.Score
    for _, goal in ipairs(goals) do
        goal.Visible = true
        goal.RescueTicks = nil
        goal.RescueSeconds = nil
    end
    for pickup, visible in pairs(pickups) do
        pickup.Visible = visible
    end
    self:Respawn(reason)
end

function player:Die(reason, cause)
    if self.State ~= "Playing" then
        return
    end
    self.State = "Dying"
    self.Lives = self.Lives - 1
    self.DeathReason = reason
    self.AnimationRequested:fire(reason)
    game.Died:fire(self, reason, cause)
end

game.Died:connect(function(who, reason)
    if who ~= player then
        return
    end
    -- ControlFrog enters Dying on the next tick. The last dying movement
    -- still runs before GameMainloopSingleFrogDiedUpdate resets the player.
    wait(reason == "Timeout" and script.TimeoutTicks.Value - 1 or script.DeathTicks.Value + 1)
    if player.Lives <= 0 then
        player.State = "GameOver"
        frog.Visible = false
    else
        player:Respawn("Death")
    end
end)

-- score.C AddFrogPoints checks one threshold per award, even at max lives.
function player:AddPoints(points, quiet, position)
    self.Score = self.Score + points
    if self.Score > 99999999 then
        self.Score = self.Score - 99999999
    end
    if script.LifeAwardScore.Value > 0 and self.Score >= self.NextLifeScore then
        self.Lives = math.min(script.MaxLives.Value, self.Lives + 1)
        self.NextLifeScore = self.NextLifeScore + script.LifeAwardScore.Value
    end
    if not quiet then
        self.ScoreAwarded:fire("Points" .. points, position or frog.Position)
    end
end

game.Jumped:connect(function(who, high, points)
    if who == player and points ~= 0 then
        player:AddPoints(points)
    end
end)

game.Landed:connect(function(who, support)
    if who ~= player or player.State ~= "Playing" then
        return
    end
    if
        support
        and support.Collision == "Checkpoint"
        and support.Visible
        and slots[support.Slot] == support
        and not support.RescueTicks
    then
        support.Visible = false
        support.RescueTicks = player.ElapsedTicks
        support.RescueSeconds = math.min(99, math.ceil(player.ElapsedTicks / 30))
        player:AddPoints(script.CheckpointPoints.Value)
        script.Rescue:Play()
        player.Rescued = player.Rescued + 1
        player.State = "Rescued"
        player.PendingGoal = support
        player:ShowCheckpointCamera()
        -- SetGameMainloopMode immediately overrides Complete with Trigger.
        player.AnimationRequested:fire("Trigger")
        -- GameMainloopSingleTriggerCollectedUpdate gates the HUD on both
        -- the camera and the checkpoint's polygon effect.
        if support.BurstFaces then
            support:BurstFaces()
        else
            wait(1)
        end
        while player.View.timer > 0 or player.View.twist ~= 0 do
            wait(1)
        end
        if player.ShowBonus then
            player:ShowBonus(support)
        end
        player.PendingGoal = nil
        if player.Rescued == #goals then
            -- GameMainloopSingleCompleteUpdate waits for the last cel.
            repeat
                wait(1)
                local length = frog:GetAnimationLength()
            until not frog.Playing or frog.AnimationTick % length == length - 1
            player.State = "Complete"
            if player.RecordResult then
                player:RecordResult(goals)
            else
                player.BestScore = math.max(player.BestScore or 0, player.Score - player.StartScore)
            end
            if player.OnGoalsCleared then
                player:OnGoalsCleared(goals)
            else
                player.LevelCompleted:fire(goals)
            end
        else
            player:Respawn("Checkpoint")
        end
    end
end)

game.PickupEaten:connect(function(item)
    local points = tonumber((item.Kind or ""):match("^fly_(%d+)$"))
    if points then
        player:AddPoints(points)
    end
    if item.Kind == "extra_life" then
        if player.Lives < script.MaxLives.Value then
            script.ExtraLife:Play()
        end
        player.Lives = math.min(script.MaxLives.Value, player.Lives + 1)
        player.ScoreAwarded:fire("ExtraLife", frog.Position)
    elseif item.Kind == "black_fly" then
        player:AddPoints(-script.ScorePenalty.Value, true)
        player.Score = math.max(0, player.Score)
        player.ScoreAwarded:fire("Penalty", frog.Position)
    end
end)

-- GameMainloopPlayUpdate runs after movement and HUD submission.
game.PostSimulation:connect(function()
    if player.IntroActive or player.ClockPaused then
        return
    end
    -- Game_timer advances in level play, independent of the countdown speed.
    if player.State == "Playing" or player.State == "Dying" then
        game.PlayTicks = game.PlayTicks + 1
    end
    if player.State ~= "Playing" then
        return
    end
    local delta = math.floor(player.TimerSpeed / 65536)
    player.Time = math.max(0, player.Time - delta)
    if player.Time > 0 then
        player.ElapsedTicks = player.ElapsedTicks + delta
    end
    -- GameCheckStatus lets a jump finish before starting the timeout message.
    if player.Time == 0 and not player.Motion.jump then
        player.TimeoutCount = player.TimeoutCount + 1
    end
end)
game.Tick:connect(function()
    if player.State == "Playing" and player.TimeoutCount >= 2 then
        player:Die("Timeout")
    end
end)
player:Restart()
