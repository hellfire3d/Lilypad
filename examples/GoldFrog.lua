-- FROG.C FrogCollectGoldFrog, HUD.C HUD_ITEM_GOLD_FROG.
local frog = script.Parent
local icon = script.Icon.Value
local floor = math.floor
local start = icon.Position
-- TargetY is authored relative to the original 240-line screen.
local function target()
    return UDim2.new(start.X, UDim.new(1, script.TargetY.Value - 240))
end
local age
game.Players.Player1.GoldReward = frog
function frog:RestoreGold()
    age = nil
    self.Collected = true
    self.Visible = false
    icon.Visible = true
    icon.Position = target()
end
if script.OnContact and script.OnContact.Value then
    game.Players.Player1.GoldTarget = frog
    frog.Echo = game:CreateSignal()
    frog.Echo:connect(function(player)
        if frog.Visible then
            script.Reply:PlayAt(player.Character, frog.Position)
        end
    end)
    frog.Touched:connect(function(player)
        local motion = player.Motion
        if player.State ~= "Playing" or motion.roll or motion.spring or motion.bounce then
            return
        end
        if motion.jump and motion.jump.mode ~= "Land" then
            return
        end
        if motion.support and motion.jump then
            motion:detach()
        end
        frog:CollectGoldFrog(player)
    end)
end
function frog:CollectGoldFrog(player)
    if self.Collected or player.GoldFrog then
        return
    end
    self.Collected = true
    self.Visible = false
    if player.RecordGold then
        player:RecordGold(true)
    else
        player.GoldFrog = true
    end
    script.Chime:Play()
    player:AddPoints(script.Points.Value, false, self.Position)
    icon.Visible = true
    if not player.RecordGold then
        script.ResultIcon.Value.Visible = true
    end
    age = 0
    if script.OnContact and script.OnContact.Value then
        wait(1)
    end
    if self.BurstFaces then
        self:BurstFaces()
    end
end

game.PostSimulation:connect(function()
    if age then
        local ticks = math.max(1, script.TravelTicks.Value)
        age = math.min(ticks, age + 1)
        icon.Position = start:Lerp(target(), age / ticks)
    end
end)
