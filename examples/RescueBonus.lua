-- HUD.C SetupHUDScript and UpdateHUDScript, single-player rescue.
local player = game.Players.Player1
local hud = script.Target.Value
local panel = hud.Rescue
local details = panel.Details
local baby = panel.Baby
local center = baby.Position
local defaultImage = baby.Image
local floor = math.floor
local firstGoal = hud.Goal1 and hud.Goal1.Position or UDim2.new(0, 16, 1, -44)
local skip = false
game.KeyPressed:connect(function(key)
    if panel.Visible and (key == script.SkipKey.Value or key == script.ConfirmKey.Value) then
        skip = true
    end
end)

local function digits(prefix, count, value)
    for i = count, 1, -1 do
        details[prefix .. i].Image = script["Digit" .. (value % 10)].Value
        value = floor(value / 10)
    end
end

-- The baby is a child of the centered panel. Its destination is in the HUD.
-- Resolve both during travel so resizing never leaves the target behind.
local function above()
    local y = -20 - panel.AbsolutePosition.Y / panel.PixelScale
    return UDim2.new(center.X, UDim.new(0, y))
end

local function middle()
    return center
end

local function travel(start, finish)
    local ticks = math.max(1, floor(script.TravelTicks.Value))
    for i = 1, ticks do
        if skip then
            break
        end
        baby.Position = start():Lerp(finish(), i / ticks)
        wait(1)
    end
    skip = false
end

function player:ShowBonus(goal)
    local icon = hud["Goal" .. goal.Slot]
    local destination = firstGoal
    for _, other in ipairs(self:GetCheckpoints()) do
        if other.Slot >= goal.Slot then
            break
        end
        local previous = hud["Goal" .. other.Slot]
        if previous and previous.Visible then
            destination = destination + UDim2.new(previous.Size.X, UDim.new())
        end
    end
    self.Time = floor(self.Time / 30) * 30
    digits("Time", 2, goal.RescueSeconds)
    digits("Points", 5, 0)
    panel.Visible = true
    details.Visible = false
    baby.Image = icon and icon.Image or defaultImage
    travel(above, middle)
    baby.Position = center
    baby.Visible = false
    details.Visible = true
    local score = 0
    local add = false
    while true do
        if skip then
            skip = false
            script.Skip:Play()
            score = score + floor(self.Time / 30) * script.PointsPerSecond.Value
            self.Time = 0
            digits("Points", 5, score)
            break
        end
        if add then
            break
        end
        if self.Time == 0 then
            add = true
        else
            if self.Time % 30 == 0 then
                score = score + script.PointsPerSecond.Value
                script.Count:Play()
            end
            self.Time = math.max(0, self.Time - 10)
            digits("Points", 5, score)
        end
        wait(1)
        baby.Visible = true
    end
    baby.Visible = true
    self:AddPoints(score, true)
    travel(middle, function()
        local origin = panel.AbsolutePosition
        local size = hud.AbsoluteSize
        local scale = hud.PixelScale
        local x = (size.X * destination.X.Scale - origin.X) / scale + destination.X.Offset
        local y = (size.Y * destination.Y.Scale - origin.Y) / scale + destination.Y.Offset
        return UDim2.fromOffset(x, y)
    end)
    panel.Visible = false
end
